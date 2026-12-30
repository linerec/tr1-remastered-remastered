// A bounded, forward-only recipe. The developer compiler resolves object IDs and
// offsets. Only the player's verified originals supply the referenced bytes.
#define NOMINMAX
#include "selfbuild.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cctype>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <bcrypt.h>
#include "home_dds.h"
#include "home_grips.h"
#include "home_anim.h"
#include "home_pages.h"
#include "home_scene.h"
#include "home_estate.h"
#include "home_rooms.h"
#include "home_lighting.h"
#include "home_mesh.h"
#include "home_tail.h"
#include "home_town.h"
#include "home_weave.h"
#pragma comment(lib, "bcrypt.lib")

namespace trmod {
namespace homebuild {
namespace {
namespace fs = std::filesystem;
using Bytes = std::vector<unsigned char>;
using Path = fs::path;
using std::string;
constexpr size_t maxFile = 1024u * 1024u * 1024u;
void check(bool ok, const string& why) {
    if (!ok) throw std::runtime_error(why);
}
bool present(const Path& p) {
    const DWORD a = GetFileAttributesW(p.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) {
        const DWORD e = GetLastError();
        check(e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND, "cannot inspect file");
        return false;
    }
    check(!(a & FILE_ATTRIBUTE_REPARSE_POINT), "unexpected link");
    return true;
}
Bytes read(const Path& p, size_t limit = maxFile) {
    check(present(p), "missing " + p.filename().string());
    const auto n = fs::file_size(p);
    check(n && n <= limit, "invalid file size");
    Bytes b(static_cast<size_t>(n));
    std::ifstream f(p, std::ios::binary);
    check(bool(f.read(reinterpret_cast<char*>(b.data()), b.size())) && f.peek() == EOF, "read failed");
    return b;
}
string digest(const Bytes& b) {
    unsigned char hash[32];
    check(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, const_cast<PUCHAR>(b.data()),
                     static_cast<ULONG>(b.size()), hash, sizeof(hash)) == 0, "SHA-256 unavailable");
    char out[65];
    for (unsigned i = 0; i < 32; ++i) sprintf_s(out + i * 2, 3, "%02x", hash[i]);
    return out;
}
bool isHash(const string& s) {
    return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == string::npos;
}
void save(const Path& path, const Bytes& data) {
    check(!present(path), "staging collision");
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    check(h != INVALID_HANDLE_VALUE, "cannot create staged file");
    DWORD wrote = 0;
    const bool ok = WriteFile(h, data.data(), static_cast<DWORD>(data.size()), &wrote, nullptr)
                 && wrote == data.size() && FlushFileBuffers(h);
    CloseHandle(h);
    check(ok, "staging write failed");
}
void move(const Path& a, const Path& b) {
    check(present(a), "missing staged file");
    present(b);
    check(MoveFileExW(a.c_str(), b.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0,
          "cannot replace " + b.filename().string());
}
string lower(string s) {
    for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}
// No arbitrary filenames from the recipe, state file or rollback journal.
void validate(const string& rel, bool output) {
    auto i = rel.find('/');
    check(i != string::npos && rel.size() < 110, "invalid asset path");
    string dir = lower(rel.substr(0,i)), name = lower(rel.substr(i+1));
    auto dot = name.find('.');
    check(dot > 0 && dot != string::npos && name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-.") == string::npos,
          "invalid asset name");
    string stem = name.substr(0,dot), ext = name.substr(dot);
    check(stem != "con" && stem != "nul" && stem != "aux" && stem != "prn" &&
          !(stem.size()==4 && (stem.find("com")==0 || stem.find("lpt")==0) && isdigit(stem[3])), "invalid device name");
    bool ok = (dir == "tex" && ext == ".dds") || (dir == "item" && ext == ".trm") ||
              (dir == "sfx" && name == "main.sfx");
    if (dir == "data") {
        if (output) {
            static const std::set<string> types = {".phd",".trg",".pdp",".tex",".map",".mot",".bik",
                ".clb",".drv",".srf",".lnd",".grp",".hgp",".rwt",".wcl",".set",".motions.json"};
            ok = stem == "gym" && types.count(ext);
        } else ok = ext == ".phd" || ext == ".tr2" || ext == ".pdp" || ext == ".trg" || ext == ".map" || ext == ".tex";
    }
    if (output) ok = ok || ((dir=="vfx" || dir=="trr_materials") && ext==".dds") ||
        (dir=="trr_sounds" && (ext==".wav" || ext==".wav.lip" || ext==".sound")) ||
        (dir=="trr_quests" && (ext==".quest" || ext==".ko.quest")) ||
        (dir=="trr_vehicles" && (ext==".vehicle" || ext==".mot" || ext==".motions.json"));
    check(ok, "unsupported asset: " + rel);
}
// What lies beside trr_home and is only looked at: Kingsmere's files, and of the films' folder what stands in the live level (the entrance
// of the caves on the hill). trr_city/NAME, trr_films/models/NAME, trr_films/sets/SET/NAME. The other films are nobody's need.
bool beside(const string& name) {
    std::vector<string> part(1);
    for (char c : name) { if (c=='/') part.emplace_back(); else part.back()+=c; }
    for (const auto& s : part)
        if (s.empty() || s.size()>=40 || s[0]=='.' || s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-.")!=string::npos) return false;
    // JOY voice: only the six sounds read by sea_voice.cpp may live below trr_city.
    if (part.size()==3 && part[0]=="trr_city" && part[1]=="sea")
        return part[2]=="visit.ogg" || part[2]=="coin.ogg" || part[2]=="knock.ogg" ||
               part[2]=="answer.ogg" || part[2]=="call.ogg" || part[2]=="whale.ogg";
    return (part[0]=="trr_city" && part.size()==2) ||
           (part[0]=="trr_films" && ((part.size()==3 && part[1]=="models") || (part.size()==4 && part[1]=="sets")));
}
struct File {
    string name, sha;
    size_t size = 0;
};
struct Op {
    string kind;
    std::vector<unsigned> ids;
    unsigned id=0, off=0, count=0, stride=0, bones=0;
};
struct Output {
    File file;
    std::vector<Op> ops;
};
struct Plan {
    std::vector<File> inputs;
    std::vector<Output> outputs;
    std::set<string> prior;   // "name sha" of files older TRR versions copied in: replaced like our own
    std::vector<string> gone; // files earlier versions made and this one has no use for
    std::vector<File> needs;  // files that come beside trr_home and are only looked at (beside)
    string hash;
};
Plan parse(const Bytes& raw) {
    Plan p;
    p.hash = digest(raw);
    std::istringstream in(string(raw.begin(),raw.end()));
    std::set<string> names;
    string cmd;
    check((in >> cmd) && cmd=="TRRH1", "unsupported Home recipe");
    size_t total=0, nops=0;
    bool inside=false;
    while (in >> cmd) {
        if (cmd=="source" || cmd=="file") {
            File f;
            check(!inside && (in >> f.name >> f.size >> f.sha) && f.size && f.size<=maxFile && isHash(f.sha),
                  "bad file record");
            total += f.size;
            check(total <= 6ull*maxFile && names.insert(lower(f.name)).second && names.size() <= 8192,
                  "duplicate asset or oversized recipe");
            if (cmd=="source") {
                check(p.outputs.empty() && f.name.size()>2 && f.name[1]=='/', "bad source");
                if (f.name[0]=='0') check(f.name=="0/"+f.sha+".bin", "invalid content name");
                else {
                    check(f.name[0]>='1' && f.name[0]<='3', "bad game");
                    validate(f.name.substr(2),false);
                }
                p.inputs.push_back(f);
            } else {
                validate(f.name,true);
                p.outputs.push_back({f,{}});
                inside=true;
            }
        } else if (cmd=="prior") {
            string name, sha;
            check(!inside && (in >> name >> sha) && isHash(sha) && p.prior.size()<4096,"bad prior record");
            validate(name,true);
            p.prior.insert(lower(name)+" "+sha);
        } else if (cmd=="gone") {
            string name;
            check(!inside && (in >> name) && p.gone.size()<1024 && names.insert(lower(name)).second,"bad gone record");
            validate(name,true);
            p.gone.push_back(name);
        } else if (cmd=="need") {
            File f;
            check(!inside && (in >> f.name >> f.size >> f.sha) && f.size && f.size<=maxFile && isHash(f.sha) && p.needs.size()<64,
                  "bad need record");
            check(beside(f.name),"bad need name");
            p.needs.push_back(f);
        } else if (cmd=="end") {
            check(inside && !p.outputs.back().ops.empty(), "missing operations");
            inside=false;
        } else if (cmd=="done") {
            check(!inside && !p.outputs.empty() && !(in>>cmd), "bad recipe ending");
            return p;
        } else {
            Op op;
            op.kind=cmd;
            check(inside && ++nops <= 1000000 && (in>>op.id), "invalid operation");
            if (cmd=="word") check(op.id<=65535, "invalid ID");
            else if (cmd=="first") check(op.id && op.id<=maxFile, "bad first build");
            else if (cmd=="repeat") {
                check((in>>op.count) && op.count && op.count<=maxFile,"bad repeat");
            } else if (cmd=="estate") {
                check(op.id<=1,"bad estate phase");
                if (!op.id) for (int k=0;k<9;++k) {
                    unsigned source;
                    check((in>>source) && source<p.inputs.size(),"bad estate input");
                    op.ids.push_back(source);
                }
            } else if (cmd=="dds") {
                check((in>>op.count) && op.count && op.count<=7,"bad DDS selection");
                for (unsigned i=0;i<op.count;++i) {
                    unsigned source;
                    check((in>>source) && source<p.inputs.size(),"bad DDS input");
                    op.ids.push_back(source);
                }
            } else if (cmd=="town" || cmd=="weave") {
                check(op.id<p.inputs.size() && (in>>op.off>>op.count) && op.off<p.inputs.size() &&
                      op.count<p.inputs.size(),"bad town input");
            } else if (cmd=="delta") {
                check(op.id<p.inputs.size(),"bad delta input");
            } else if (cmd=="grips" || cmd=="rider" || (cmd=="rooms" || cmd=="lighting") || cmd=="nav" || cmd=="scene" ||
                       cmd=="pages" || cmd=="objects" || cmd=="meshes") {
                check(op.id<p.inputs.size(),"invalid Home input");
                if (cmd=="scene") {
                    check((in>>op.off>>op.count) && op.off<=1 && op.count && op.count<=maxFile,"bad scene size");
                } else if (cmd=="grips" || cmd=="rider" || (cmd=="rooms" || cmd=="lighting") || cmd=="nav") {
                    check((in>>op.off) && op.off<p.inputs.size(),"bad actor or level");
                    if (cmd!="grips") check((in>>op.count) && op.count<p.inputs.size(),"bad level");
                    if ((cmd=="rooms" || cmd=="lighting")) check((in>>op.stride) && op.stride<p.inputs.size(),"bad room input");
                }
            } else {
                check(op.id<p.inputs.size() && (in>>op.off>>op.count) && op.count && op.count<=maxFile,
                      "invalid source range");
                if (cmd=="tile") {
                    check(op.count==65536 && (in>>op.stride>>op.bones) && op.stride<p.inputs.size(),
                          "bad palette");
                } else if (cmd=="layer") {
                    check(op.count<=65536 && (in>>op.stride) && op.stride<=65535, "bad remap");
                } else if (cmd=="frames")
                    check((in>>op.stride>>op.bones) && op.bones && op.bones<=64 && op.stride<=512 && op.stride>=18,
                          "bad animation block");
                else if (cmd=="vertices") {
                    check((in>>op.stride) && op.stride<=2047, "invalid layer");
                } else check(cmd=="copy", "unknown operation");
            }
            p.outputs.back().ops.push_back(op);
        }
    }
    throw std::runtime_error("truncated recipe");
}
void word(Bytes& b, unsigned w) {
    b.push_back(static_cast<unsigned char>(w));
    b.push_back(static_cast<unsigned char>(w>>8));
}
// objimport.tr2_frame_to_tr1: retain the box and offset, expand single-axis
// rotations and reverse word order for full XYZ rotations.
void frame(Bytes& dst, const unsigned char* p, size_t n, unsigned bones) {
    dst.insert(dst.end(),p,p+18);
    word(dst,bones);
    size_t k=18;
    auto take = [&]() -> unsigned {
        check(k+2<=n,"short rotation block");
        k+=2;
        return p[k-2] | (p[k-1]<<8);
    };
    for (unsigned i=0;i<bones;++i) {
        unsigned a=take(), axis=a>>14;
        unsigned rot=axis ? ((a&1023u) << (10*(3-axis))) : ((a<<16) | take());
        word(dst,rot);
        word(dst,rot>>16);
    }
}
Bytes compose(const Output& o, const std::vector<Bytes>& sources) {
    Bytes b;
    size_t limit=o.file.size;   // a first build that a later operation replaces may be longer than the file
    b.reserve(limit);
    scene::Result scenery, village;
    size_t sceneId=sources.size();
    auto append=[&](const Bytes& part) {
        check(part.size()<=limit-b.size(),"Home output overrun");
        b.insert(b.end(),part.begin(),part.end());
    };
    for (const auto& op : o.ops) {
        if (op.kind=="first") {
            check(b.empty(),"late first build");
            b.reserve(limit=op.id);
            continue;
        }
        size_t remain=limit-b.size();
        if (op.kind=="word") {
            check(remain>=2,"ID overrun");
            word(b,op.id);
            continue;
        }
        if (op.kind=="repeat") {
            check(size_t(op.id)+op.count<=b.size() && op.count<=remain,"invalid prior range");
            size_t start=b.size();
            b.resize(start+op.count);
            memcpy(b.data()+start,b.data()+op.id,op.count);
            continue;
        }
        if (op.kind=="estate") {
            if (!op.id) {
                check(village.vertices.empty() && remain>=200463912,"wrong estate size");
                village=estate::build(sources,op.ids);
                append(village.indices);
                village.indices={};
            } else {
                check(!village.vertices.empty(),"missing estate");
                append(village.vertices);
                village={};
            }
            continue;
        }
        if (op.kind=="dds") {append(dds::build(op.id,sources,op.ids)); continue;}
        const Bytes& s=sources[op.id];
        // Both replace what the operations before them made: the level of version 3.0.
        if (op.kind=="town") {
            b=town::build(s,sources[op.off],sources[op.count],b,o.file.size);
            limit=o.file.size;
            continue;
        }
        if (op.kind=="weave") {
            b=weave::build(s,sources[op.off],sources[op.count],b,o.file.size);
            limit=o.file.size;
            continue;
        }
        if (op.kind=="delta") {
            b=town::delta({s.data(),s.size()},{b.data(),b.size()},o.file.size);
            limit=o.file.size;
            continue;
        }
        if (op.kind=="scene") {
            check(op.count<=remain,"scene overrun");
            if (op.off==0) {
                check(sceneId==sources.size(),"duplicate scenery");
                sceneId=op.id;
                scenery=scene::build(s,sources,op.count,remain-op.count);
                check(scenery.indices.size()==op.count,"scene index mismatch");
                append(scenery.indices);
                scenery.indices.clear();
            } else {
                check(sceneId==op.id && scenery.vertices.size()==op.count,"scene vertex mismatch");
                append(scenery.vertices);
                scenery={};
            }
            continue;
        }
        if (op.kind=="grips") {append(grips::make(s,sources[op.off])); continue;}
        if (op.kind=="pages") {append(pages::build(s,sources)); continue;}
        if (op.kind=="objects") {append(pages::objects(s,sources)); continue;}
        if (op.kind=="lighting") {append(lighting::make(s,sources[op.off],sources[op.count],sources[op.stride])); continue;}
        if (op.kind=="rooms") {append(rooms::make(s,sources[op.off],sources[op.count],sources[op.stride])); continue;}
        if (op.kind=="meshes") {append(meshes::build(s,sources)); continue;}
        if (op.kind=="nav") {
            home_tail::nav(b,s,sources[op.off],sources[op.count],remain);
            continue;
        }
        if (op.kind=="rider") {
            home_anim::rider(b,s,sources[op.off],sources[op.count],remain);
            continue;
        }
        if (op.kind=="tile") {
            const Bytes& pal=sources[op.stride];
            check(size_t(op.bones)+768<=pal.size() && size_t(op.off)+131072<=s.size() && remain>=65536,
                  "invalid tile bounds");
            unsigned char lut[32768]={};
            for (unsigned k=0;k<65536;++k) {
                unsigned at=op.off+2*k;
                unsigned pixel=s[at] | (s[at+1]<<8);
                if (!(pixel & 32768)) { b.push_back(0); continue; }
                auto& nearest=lut[pixel & 32767];
                if (!nearest) {
                    int best=3*256*256;
                    for (unsigned i=1;i<256;++i) {
                        int d=0;
                        for (unsigned c=0;c<3;++c) {
                            int rgb=((pixel>>(10-5*c)) & 31)*8;
                            int delta=rgb-std::min(255,4*pal[op.bones+3*i+c]);
                            d+=delta*delta;
                        }
                        if (d<best) { best=d; nearest=static_cast<unsigned char>(i); }
                    }
                }
                b.push_back(nearest);
            }
            continue;
        }
        if (op.kind=="layer") {
            check(size_t(op.off)+2<=s.size() && remain>=2 &&
                  unsigned(s[op.off]+(s[op.off+1]<<8))+1==op.count, "source layer mismatch");
            word(b,op.stride);
            continue;
        }
        const bool frames=op.kind=="frames";
        bool vertices=op.kind=="vertices";
        size_t len=size_t(op.count)*(frames ? op.stride : vertices ? 20 : 1);
        check(op.off<=s.size() && len<=s.size()-op.off, "source overrun");
        const auto* data=s.data()+op.off;
        if (!frames) {
            check(len<=remain, "copy overrun");
            size_t start=b.size();
            b.insert(b.end(),data,data+len);
            if (vertices) {
                // wide_tex.h on the 20-byte disk layout, preserving all lighting and UVs.
                for (size_t j=start;j<b.size();j+=20) {
                    unsigned w=b[j+6] | (b[j+7]<<8);
                    if (w>=32768) w=((65535-w)&4095)*8;
                    if (op.stride>255) w=65535-(((op.stride>>8)<<12) | std::min(4095u,(w+4)/8));
                    b[j+6]=static_cast<unsigned char>(w);
                    b[j+7]=static_cast<unsigned char>(w>>8);
                    b[j+11]=static_cast<unsigned char>(op.stride);
                }
            }
        } else {
            check(size_t(op.count)*(20+op.bones*4)<=remain, "frame overrun");
            for (size_t k=0;k<len;k+=op.stride) frame(b,data+k,op.stride,op.bones);
        }
    }
    check(b.size()==o.file.size && digest(b)==o.file.sha,"output mismatch: "+o.file.name);
    return b;
}

// Stage everything on the same volume. A flushed journal is visible before
// the first replacement. Its rename to "installed" is the commit point.
struct Change {
    string name, before, after;
};
using Changes = std::vector<Change>;
Bytes record(const string& key, const Changes& entries) {
    string s=key+"\n";
    for (auto& e:entries) s+=e.name+" "+e.before+" "+e.after+"\n";
    return Bytes(s.begin(),s.end());
}
Changes load(const Path& path, string& key) {
    Changes list;
    if (!present(path)) return list;
    auto b=read(path,4*1024*1024);
    std::istringstream in(string(b.begin(),b.end()));
    check((in>>key) && isHash(key),"invalid Home state");
    Change e;
    while (in>>e.name) {
        validate(e.name,true);
        check((in>>e.before>>e.after) && (e.before=="-" || isHash(e.before)) && (e.after=="-" || isHash(e.after)),"bad journal");
        list.push_back(e);
    }
    check(!list.empty() && b==record(key,list),"truncated journal");
    return list;
}
Path asset(const Path& dir, const string& name) {
    auto path=dir/name;
    present(path.parent_path());
    return path;
}
string fingerprint(const Path& path) {
    return present(path) ? digest(read(path)) : "-";
}
void erase(const Path& path) {
    if (present(path)) check(DeleteFileW(path.c_str())!=0,"cannot clear staging file");
}
struct Store {
    Path one, cache, data, journal;
    explicit Store(const Path& dir):one(dir),cache(dir/"trr_home_cache"),data(dir/"trr_home"),journal(cache/"pending") {
        present(cache);
        present(data);
    }
    void recover() {
        string key;
        auto pending=load(journal,key);
        if (pending.empty()) return;
        for (auto& e:pending) {
            const Path dst=asset(one,e.name);
            const string now=fingerprint(dst);
            if (now==e.before) continue;
            check(now==e.after,"changed during rollback: "+e.name);
            if (e.before=="-") erase(dst);
            else {
                const Path prev=cache/e.before;
                check(fingerprint(prev)==e.before,"missing rollback copy");
                const Path tmp=cache/"restore.tmp";
                erase(tmp);
                save(tmp,read(prev));
                move(tmp,dst);
            }
        }
        erase(journal);
    }
    Result apply(const Plan& p, Progress cb) {
        string key;
        std::map<string,string> last, originals;
        for (auto& e:load(cache/"installed",key)) last[lower(e.name)]=e.after;
        std::vector<Bytes> src;
        // Verify every input before writing anything. A matching backup may
        // stand in for stock only when we can identify our own replacement.
        std::map<string,string> wanted;
        for (auto& o:p.outputs) wanted[lower(o.file.name)]=o.file.sha;
        bool same=key==p.hash;
        // What comes beside trr_home: that it is there and whole. Its hash is looked at only before a build.
        for (const auto& f:p.needs) {
            const Path path=asset(one,f.name);
            const string folder=f.name.substr(0,f.name.find('/'));
            check(present(path),"missing "+f.name+": copy the folder "+folder+" too");
            check(fs::file_size(path)==f.size && (same || digest(read(path,f.size))==f.sha),
                  "not of this version: "+f.name+": copy the folder "+folder+" again");
        }
        for (const auto& f:p.inputs) {
            Path path;
            if (f.name[0]=='0') path=data/f.name.substr(2);
            else {
                Path dir=one.parent_path()/f.name.substr(0,1);
                present(dir);
                path=asset(dir,f.name.substr(2));
                string name=lower(f.name.substr(2));
                if (f.name[0]=='1' && wanted.count(name)) {
                    originals[name]=f.sha;
                    auto current=fingerprint(path);
                    if (current==last[name] || current==wanted[name]) path=cache/f.sha;
                    else check(current==f.sha,"need original Steam 25209630: "+f.name);
                }
            }
            auto bytes=read(path,f.size);
            check(bytes.size()==f.size && digest(bytes)==f.sha,"SHA-256 mismatch: "+f.name);
            src.push_back(std::move(bytes));
        }
        Changes list;
        for (auto& o:p.outputs) {
            const auto& f=o.file;
            string name=lower(f.name);
            string current=fingerprint(asset(one,f.name));
            if (current!=f.sha) {
                same=false;
                check(current=="-" || current==last[name] || current==originals[name] ||
                      p.prior.count(name+" "+current),
                      "preserving unknown file: "+f.name);
            }
            list.push_back({f.name,current,f.sha});
        }
        // Files of earlier versions that this one does not read. Only TRR's own bytes go, and a copy stays in the cache.
        for (auto& gone:p.gone) {
            const string name=lower(gone), current=fingerprint(asset(one,gone));
            if (current=="-" || (current!=last[name] && !p.prior.count(name+" "+current))) continue;
            same=false;
            list.push_back({gone,current,"-"});
        }
        if (same) return Result::current;
        if (!present(cache)) fs::create_directory(cache);
        auto tmp=cache/"write.tmp";
        std::vector<Path> stages;
        for (size_t i=0;i<list.size();++i) {
            if (cb) cb(static_cast<unsigned>(i),static_cast<unsigned>(list.size()));
            const Change& e=list[i];
            Path dst=asset(one,e.name);
            if (!present(dst.parent_path())) fs::create_directory(dst.parent_path());
            Path stage=cache/("stage"+std::to_string(i));
            stages.push_back(stage);
            erase(stage);
            if (e.before==e.after) continue;
            if (e.before!="-") {
                Path old=cache/e.before;
                if (!present(old)) {
                    erase(tmp);
                    save(tmp,read(dst));
                    check(fingerprint(tmp)==e.before,"backup mismatch");
                    move(tmp,old);
                }
                check(fingerprint(old)==e.before,"corrupt backup");
            }
            if (e.after=="-") continue;
            save(stage,compose(p.outputs[i],src));
            check(fingerprint(stage)==e.after,"staging mismatch");
        }
        erase(tmp);
        save(tmp,record(p.hash,list));
        move(tmp,journal);
        try {
            for (size_t i=0;i<list.size();++i) {
                auto& e=list[i];
                if (e.before==e.after) continue;
                Path dst=asset(one,e.name);
                check(fingerprint(dst)==e.before,"destination changed: "+e.name);
                if (e.after=="-") erase(dst);
                else move(stages[i],dst);
            }
            move(journal,cache/"installed");
        } catch (...) {
            recover();
            throw;
        }
        return Result::installed;
    }
};
}

Result run(const wchar_t* one, Progress progress, string& report) noexcept {
    try {
        Store store(one);
        auto file=store.data/"home.recipe";
        if (!present(file) && !present(store.journal)) return Result::absent;
        // A second launch must not roll back a live installation.
        HANDLE lock=CreateMutexW(nullptr,FALSE,L"Local\\TRR_HomeBuild_1");
        check(lock!=nullptr,"cannot create lock");
        struct Lock {
            HANDLE h;
            bool owned;
            ~Lock() { if (owned) ReleaseMutex(h); CloseHandle(h); }
        } guard{lock,false};
        auto rc=WaitForSingleObject(lock,INFINITE);
        guard.owned=rc==WAIT_OBJECT_0 || rc==WAIT_ABANDONED;
        check(guard.owned,"cannot obtain lock");
        store.recover();
        if (!present(file)) return Result::absent;
        Plan p=parse(read(file,32*1024*1024));
        auto status=store.apply(p,progress);
        report=(status==Result::current ? "verified, skipped " : "installed ")+
               std::to_string(p.outputs.size())+" files, recipe "+p.hash;
        return status;
    } catch (const std::exception& e) {
        report=e.what();
    } catch (...) { report="unexpected error"; }
    return Result::failed;
}
}
}
