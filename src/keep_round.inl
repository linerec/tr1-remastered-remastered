// JOY keep. Included inside nights. Sunday clears last Saturday's card.
// A change of shift clears the small things, even across New Year's Eve.
#ifndef NIGHT_OFFLINE
std::wstring bookFile;
void loadBook() {
    bookFile.clear();
    wchar_t root[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",root,MAX_PATH);
    if(!n || n>=MAX_PATH-40) return;
    bookFile=std::wstring(root)+L"\\TRR";
    CreateDirectoryW(bookFile.c_str(),nullptr);
    bookFile+=L"\\Kingsmere-round.bin";
    std::vector<uint8_t> data;
    auto inspect=[](const std::vector<uint8_t>& bytes) {
        keep::Book b;
        if(bytes.size()!=sizeof b && bytes.size()!=24) return kept::Broken; // DAGGER roofs: previous card
        memcpy(&b,bytes.data(),bytes.size()); // DAGGER roofs
        if(b.tag!=keep::Book{}.tag) return kept::Later;
        return unsigned(b.shift)<365 && b.saturday>=-1 && b.saturday<365 && unsigned(b.boots)<=2 &&
            unsigned(b.door)<4 && b.marks<131072?kept::Whole:kept::Broken;
    };
    auto status=kept::read(bookFile,data,128,inspect);
    if(status==kept::NotOurs) bookFile.clear();
    if(status==kept::Good) memcpy(&keep::book,data.data(),data.size()); // DAGGER roofs
}
void saveBook() {
    static int retry=0;
    if(!keep::dirty || bookFile.empty() || --retry>0) return;
    keep::dirty=!kept::write(bookFile,&keep::book,sizeof keep::book);
    retry=keep::dirty?150:0;
}
#else
void loadBook() {}
void saveBook() {}
#endif
int edition(int day) {
    for(int i=0;i<8;++i) {
        int d=(day+i)%365;
        if((d+2)%7==5) return d;
    }
    return -1;
}
void morning(int day,float hour) {
    using namespace keep;
    const int shift=hour<7?(day+364)%365:day;
    if(book.shift!=shift) {
        dirty|=book.marks!=0;
        book.shift=shift; book.marks=0; book.door=0;
    }
    if(book.saturday>=0 && book.saturday!=edition(day)) {
        book.saturday=-1; book.boots=0; dirty=true;
    }
    if(w.night<0 || w.age) return;
    if(has(Tea)) { w.tea.drink=110; w.tea.t=1300; w.tea.aboard=true; }
    if(has(Bird)) { w.roof.t=421; w.roof.saved=true; }
    if(has(Won)) { w.wash.t=230; w.wash.won=true; }
    if(has(Orange)) w.wash.kick=140;
    if(has(Power)) { w.cut.t=560; w.cut.after=168; w.cut.sorry=true; }
    if(has(Mate)) { w.quay.t=540; w.quay.helped=true; }
    if(has(Moon)) { w.lost.t=800; w.lost.taken=true; w.lost.tied=true; }
}
