#include "graph.hpp"
#include <random>

namespace physical {
// Jacobi wire-length relaxation followed by recursive density legalization.
// Fixed pads and memory ports anchor the movable cells in physical space.
vector<Site> place(const Circuit& c,vector<Site> sites) {
    unsigned n=c.cells.size();
    if(n>sites.size()) throw runtime_error("insufficient logic sites");
    if(!n) return {};
    std::map<Id,unsigned> index;
    vector<Point> points;
    std::mt19937 rng(173);
    for(auto& cell:c.cells) {
        if(!index.emplace(cell.id,points.size()).second) throw runtime_error("duplicate cell");
        points.push_back(sites[rng()%sites.size()].pos);
    }
    for(auto [id,pt]:c.fixed) {index.emplace(id,points.size());points.push_back(pt);}
    vector<std::pair<unsigned,unsigned>> edges;
    vector<int> degree(points.size());
    auto add=[&](Id src,unsigned dst) {
        auto i=index.find(src);
        if(i==index.end()) throw runtime_error("missing producer "+to_string(src));
        edges.emplace_back(i->second,dst);++degree[i->second];
    };
    for(unsigned i=0;i<n;++i) for(auto p:c.cells[i].inputs) add(p,i);
    for(auto [id,pt]:c.targets) {add(id,points.size());points.push_back(pt);}
    struct Neighbor {unsigned index;double w;};
    vector<vector<Neighbor>> adj(n);
    for(auto [a,b]:edges) {
        double w=1.0/std::sqrt(std::max(1,degree[a]));
        if(a<n) adj[a].push_back({b,w});
        if(b<n) adj[b].push_back({a,w});
    }
    struct Center {double x,y;};
    vector<Center> loc,ideal(n);
    for(auto pt:points) loc.push_back({double(pt.x),double(pt.y)});
    vector<Site> result(n);
    vector<Id> order(n);
    std::iota(order.begin(),order.end(),0);
    // Precompute the region splits once. Each region has a hard capacity.
    struct Split {unsigned lo,hi,mid;bool x;};
    vector<Split> splits;
    auto partition=[&](auto&& self,unsigned l,unsigned r,unsigned a,unsigned b)->void {
        if(r-l<=1) {result[l]=sites[(a+b)/2];return;}
        int xmin=INT32_MAX,ymin=xmin,xmax=0,ymax=0;
        for(unsigned j=a;j<b;++j) {
            Point t=sites[j].pos;
            xmin=std::min(xmin,t.x);xmax=std::max(xmax,t.x);
            ymin=std::min(ymin,t.y);ymax=std::max(ymax,t.y);
        }
        bool x=xmax-xmin>2*(ymax-ymin);
        unsigned mid=(l+r)/2,cut=a+uint64_t(mid-l)*(b-a)/(r-l);
        std::nth_element(sites.begin()+a,sites.begin()+cut,sites.begin()+b,[x](Site u,Site v){
            auto key=[x](Site s){return std::tuple{x?s.pos.x:s.pos.y,s.tile,s.slot};};
            return key(u)<key(v);
        });
        splits.push_back({l,r,mid,x});
        self(self,l,mid,a,cut);self(self,mid,r,cut,b);
    };
    partition(partition,0,n,0,sites.size());
    vector<Site> placed(n);
    for(unsigned round=0;round<27;++round) {
        for(int iter=0;iter<(round==0?32:4);++iter) {
            for(unsigned i=0;i<n;++i) {
                double w=0.1+round*0.03,x=w*loc[i].x,y=w*loc[i].y;
                for(auto e:adj[i]) {
                    x+=e.w*loc[e.index].x;
                    y+=e.w*loc[e.index].y;
                    w+=e.w;
                }
                ideal[i]={x/w,y/w};
            }
            std::copy(ideal.begin(),ideal.end(),loc.begin());
        }
        for(auto s:splits) std::nth_element(order.begin()+s.lo,order.begin()+s.mid,order.begin()+s.hi,
            [&](unsigned a,unsigned b){
                double x=s.x?loc[a].x:loc[a].y,y=s.x?loc[b].x:loc[b].y;
                return x==y?a<b:x<y;
            });
        for(unsigned j=0;j<n;++j) {
            unsigned i=order[j];
            placed[i]=result[j];
            auto pt=placed[i].pos;
            loc[i]={double(pt.x),double(pt.y)};
        }
    }
    unsigned long long length=0;
    for(auto [a,b]:edges) length+=std::abs(loc[a].x-loc[b].x)+2*std::abs(loc[a].y-loc[b].y);
    std::cerr<<n<<" cells, "<<edges.size()<<" connections, weighted length "<<length<<"\n";
    return placed;
}
}
