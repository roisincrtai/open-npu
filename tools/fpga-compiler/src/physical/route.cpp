#include "graph.hpp"
#include <queue>

namespace physical {
namespace {
struct State {
    Id tree=none, visit=0, next=none, arc=none;
    int cost=0, use=0, history=0;
};
struct Work {
    int score,cost;
    Id wire;
    bool operator<(const Work& w) const {return score>w.score;}
};
}
void route(const Graph& g,vector<Tree>& nets) {
    std::stable_sort(nets.begin(),nets.end(),[](auto& a,auto& b){return a.sinks.size()>b.sinks.size();});
    vector<State> s(g.pos.size());
    for(Id i=0;i<nets.size();++i) {
        auto& n=nets[i];
        if(s.at(n.root).tree!=none) throw runtime_error("multiple drivers on track "+to_string(n.root));
        s[n.root].tree=i;
        for(auto dst:n.sinks) {
            if(dst!=n.root && g.start.at(dst)==g.start.at(dst+1))
                throw runtime_error("disconnected destination "+to_string(dst));
        }
        auto p=g.pos[n.root];
        std::sort(n.sinks.begin(),n.sinks.end(),[&](Id a,Id b){
            return p.distance(g.pos[a])<p.distance(g.pos[b]);
        });
    }
    Id visit=0;
    vector<Work> q;
    for(int pass=0;pass<70;++pass) {
        unsigned long long probes=0;
        unsigned active=0,connections=0;
        for(Id i=0;i<nets.size();++i) {
            auto& n=nets[i];
            if(pass && std::none_of(n.path.begin(),n.path.end(),[&](auto v){return s[v.dst].use>1;})) continue;
            for(auto step:n.path) --s[step.dst].use;
            n.path.clear();
            ++active;
            for(Id sink:n.sinks) {
                if(s[sink].tree==i) continue;
                ++connections;
                Point goal=g.pos[n.root],end=g.pos[sink];
                int best=goal.distance(end);
                // Grow a Steiner tree from the closest already routed branch.
                for(auto st:n.path) {
                    int d=g.pos[st.dst].distance(end);
                    if(d<best) {goal=g.pos[st.dst];best=d;}
                }
                ++visit;
                s[sink].visit=visit;s[sink].cost=0;
                q.clear();q.push_back({0,0,sink});
                Id found=none;
                unsigned expanded=0;
                while(!q.empty() && expanded<300000) {
                    std::pop_heap(q.begin(),q.end());
                    auto w=q.back();q.pop_back();
                    Id v=w.wire;
                    if(w.cost!=s[v].cost) continue;
                    ++expanded;
                    for(Id a=g.start[v];a<g.start[v+1];++a) {
                        Id u=g.arcs[a].src;
                        auto& st=s[u];
                        if(st.tree==i) {
                            st.next=v;st.arc=a;found=u;break;
                        }
                        if(g.start[u]==g.start[u+1] || st.tree!=none) continue;
                        int cost=w.cost+4+st.history+st.use*(12+pass*7);
                        if(st.visit==visit && st.cost<=cost) continue;
                        st.next=v;st.arc=a;st.visit=visit;st.cost=cost;
                        int distance=goal.distance(g.pos[u]);
                        q.push_back({cost+distance*(pass<4?3:2),cost,u});
                        std::push_heap(q.begin(),q.end());
                    }
                    if(found!=none) break;
                }
                probes+=expanded;
                if(found==none) throw runtime_error("no path "+to_string(n.root)+" -> "+to_string(sink)+
                    " after "+to_string(expanded)+" expansions, net "+to_string(i));
                for(Id u=found;u!=sink;) {
                    Id v=s[u].next;
                    n.path.push_back({v,s[u].arc});
                    s[v].tree=i;
                    ++s[v].use;
                    u=v;
                }
            }
            // Only roots stay permanently claimed between net searches.
            for(auto step:n.path) s[step.dst].tree=none;
            if(!pass && active%5000==0) std::cerr<<active<<" nets, "<<probes<<" expansions\n";
        }
        unsigned conflicts=0;
        for(auto& st:s) if(st.use>1) {
            ++conflicts;
            st.history+=12*(st.use-1);
        }
        std::cerr<<"route pass "<<pass+1<<" nets "<<active<<" sinks "<<connections
                 <<" expanded "<<probes<<" contested tracks "<<conflicts<<"\n";
        if(!conflicts) {
            // Validate direction, continuity and exclusive track ownership.
            for(Id i=0;i<nets.size();++i) {
                for(auto [dst,a]:nets[i].path) {
                    if(a<g.start[dst] || a>=g.start[dst+1] || s[g.arcs[a].src].tree!=i || s[dst].tree!=none)
                        throw runtime_error("invalid routed tree");
                    s[dst].tree=i;
                }
                for(Id dst:nets[i].sinks) if(s[dst].tree!=i) throw runtime_error("unrouted sink");
            }
            return;
        }
    }
    throw runtime_error("routing congestion did not converge");
}
}
