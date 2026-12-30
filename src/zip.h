// The cadets' aerial runway. Metres, seconds, y up. Endpoints and the
// surveyed wire profile come from ZIPW in the same file as the towers.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace trmod { namespace city { struct Moving; } namespace zip {
constexpr double g = 9.81, mass = 68, tension = 60000;
constexpr double bar = .64, reach = 1.96;
struct Wire {
    float x, z, dx, dz, length, high, low, dip, runout, rise;
    // A parabolic cable with a rising tail. Match the tangent at the
    // beginning of the runout. The low point is before the tyre stack.
    double height(double s) const {
        const double a = length-runout, f = s/a;
        const double slope = (high-low-4*dip+rise*runout*.5)/(a+runout*.5);
        if (s <= a) return high-s*slope-4*dip*f*(2-f);
        const double d = length-s;
        return low-rise*d+.5*(slope+rise)*d*d/runout;
    }
    // Deflection of a taut string under a point load at u.
    double sag(double s, double u) const {
        return mass*g/tension*(std::min)(s,u)*(length-(std::max)(s,u))/length;
    }
    double loaded(double s) const { return height(s)-sag(s,s); }
    double grade(double s) const { return (loaded(s+.01)-loaded(s-.01))/.02; }
};
static_assert(sizeof(Wire)==40, "fit_m_line.py");
struct Ride {
    double at=0, speed=2.9, time=0, credit=0, swing=0, side=0, rate=0, sway=0, boot=0;
    bool stopped=false;
    double energy(const Wire& w) const { return g*w.loaded(at)+.5*speed*speed; }
    void advance(const Wire& w, double seconds, bool brake=false, double wind=0) {
        // A work integral in short fixed steps, also used by the test clock.
        constexpr double dt=1./240;
        credit+=seconds;
        while (!stopped && credit+1e-10>=dt) {
            credit-=dt;
            time+=dt;
            const double slope=w.grade(at), cosine=1/std::sqrt(1+slope*slope);
            const double d=w.length-at;
            boot+=((brake?1.:0.)-boot)*dt*6;
            // Tuck into the wind on the span. Extend legs to brake.
            const double air=.5*1.225*(.24+.19*boot)/mass;
            const double rolling=.012*g*cosine;
            const double soles=boot*1.45*(std::min)(1.,speed/12.);
            const double tyres=d<65 ? .65/(d+1) : 0;
            const double loss=rolling+soles+(air+tyres)*speed*speed;
            const double accel=-g*slope*cosine-loss;
            const double next=(std::min)(double(w.length),at+cosine*dt*(std::max)(.0,speed+.5*dt*accel));
            const double dh=w.loaded(next)-w.loaded(at);
            const double work=loss*std::hypot(next-at,dh);
            const double v2=speed*speed-2*(work+g*dh);
            const double v=std::sqrt((std::max)(0.,v2));
            // A damped pendulum about the bar. Side wind is signed.
            rate+=(-g*std::sin(swing)-accel*cosine*std::cos(swing)-2.8*rate)*dt;
            sway+=(wind*(.25+.063*speed)-g*std::sin(side)-2.3*sway)*dt;
            swing+=rate*dt; side+=sway*dt;
            at=next; speed=v;
            stopped=at>=w.length || speed<.01;
        }
    }
};

// Control thread. Pose is the contact passed to the hook's existing line rider.
struct Pose {
    float x=0,y=0,z=0,yaw=0,pitch=0,roll=0,braking=0,speed=0,grade=0;
    bool bar=false,release=false,arrived=false;
};
struct Frame {
    Wire wire{};
    double old=0, at=0, returning=0, was=0;
    bool aboard=false,hand=false;
};
void load(const void* data,size_t bytes);
bool step(float x,float y,float z,bool grab,bool let,bool brake,int climb,float wind,Pose& p);
void leave();
void interrupt();
Frame frame();
float speed();
bool test(const char* cmd, double seconds, double out[4]);
void draw(const Frame& f,std::vector<city::Moving>& out,float share);
} }
