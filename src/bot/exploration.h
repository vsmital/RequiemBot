#pragma once
#include "gear.h"
#include <istream>
#include <ostream>
#include <iomanip>
#include <string>

namespace requiem {
struct Exploration {
    Waypoints map;
    static constexpr unsigned limit=2048, none=~0u;
    struct Track {
        unsigned anchor=none, time{};
        Location prev{};
        bool falling{};
    };
    static bool valid(Location p) {
        return std::abs(p.x)<65536 && std::abs(p.y)<65536 && std::abs(p.z)<65536;
    }
    // A track belongs to one uninterrupted life. Never connect adjacent actors.
    void sample(Track& t,unsigned now,Location p,bool dense=false) {
        if (!valid(p)) { t={}; return; }
        auto& nodes=map.nodes;
        if (t.anchor!=none && (now-t.time>300 || t.prev.range(p)>12 ||
                              std::abs(t.prev.y-p.y)>16)) t={};
        float dy=p.y-t.prev.y;
        float step=t.prev.range(p);
        t.prev=p;
        t.time=now;
        bool crossing=false;
        if (t.anchor!=none) {
            Location a=nodes[t.anchor].p;
            if (dy < -1-step*.55f) t.falling=true;
            if (t.falling && dy<-.25f) return;
            // A short step can cross another trail between regular samples.
            crossing=!t.falling && a.range(p)<8 && std::abs(a.y-p.y)<4;
            if (crossing && a.range(p)<4) return;
        }
        unsigned j=none;
        float best=crossing ? (dense ? 2.5f : 1.75f) : 4.5f;
        for (unsigned i=0;i<nodes.size();++i) {
            auto a=nodes[i].p;
            if (std::abs(a.y-p.y)>1.25f || std::abs(a.x-p.x)>best) continue;
            float d=a.range(p);
            if (d<best) { best=d; j=i; }
        }
        if (j==none) {
            if (crossing) return;
            if (nodes.size()>=limit) { t={}; return; }
            j=unsigned(nodes.size());
            nodes.push_back({p,{}});
        }
        if (t.anchor!=none && t.anchor!=j) {
            auto a=nodes[t.anchor].p,b=nodes[j].p;
            float d=a.range(b),rise=b.y-a.y;
            if (!t.falling && d<=18 && std::abs(rise)<=1+.5f*d) {
                map.connect(t.anchor,j);
                map.connect(j,t.anchor);
            } else if (d<=32 && rise<-3 && rise>=-64) {
                map.connect(t.anchor,j);
            }
        }
        t.anchor=j;
        t.falling=false;
    }
    // Compact only between matches or on a snapshot. Live tracks retain their indices.
    void compact() {
        std::vector<unsigned> index(map.nodes.size(),none);
        for (auto& n:map.nodes) for (auto j:n.links) index[j]=0;
        unsigned count=0;
        for (unsigned i=0;i<index.size();++i)
            if (index[i]!=none || !map.nodes[i].links.empty()) index[i]=count++;
        if (!count || count==index.size()) return;
        for (unsigned i=0;i<index.size();++i) if (index[i]!=none) {
            for (auto& j:map.nodes[i].links) j=index[j];
            if (index[i]!=i) map.nodes[index[i]]=std::move(map.nodes[i]);
        }
        map.nodes.resize(count);
    }
    void save(std::ostream& out,const char* key) const {
        out<<"RQB2 "<<key<<' '<<map.nodes.size()<<'\n'<<std::setprecision(9);
        for (auto& n:map.nodes) {
            out<<n.p.x<<' '<<n.p.y<<' '<<n.p.z<<' '<<n.links.size();
            for (auto j:n.links) out<<' '<<j;
            out<<'\n';
        }
    }
    bool load(std::istream& in,const char* key) {
        std::string version,name;
        unsigned count;
        if (!(in>>std::setw(16)>>version>>std::setw(16)>>name>>count) ||
            version!="RQB2" || name!=key || !count || count>limit) return false;
        Waypoints next;
        next.nodes.resize(count);
        for (unsigned i=0;i<count;++i) {
            auto& p=next.nodes[i].p;
            unsigned degree;
            if (!(in>>p.x>>p.y>>p.z>>degree) || !valid(p) || degree>64) return false;
            for (unsigned k=0,j;k<degree;++k) {
                if (!(in>>j) || j>=count || j==i) return false;
                next.connect(i,j);
            }
        }
        if (!(in>>std::ws).eof()) return false;
        for (auto& n:next.nodes) for (auto j:n.links) {
            auto q=next.nodes[j].p;
            float d=n.p.range(q),rise=q.y-n.p.y;
            if (!(d<=18 && std::abs(rise)<=1+.5f*d) &&
                !(d<=32 && rise<-3 && rise>=-64)) return false;
        }
        map=std::move(next);
        return true;
    }
};
}
