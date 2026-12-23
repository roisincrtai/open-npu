#include "inference.hpp"
#include <cmath>
#include <algorithm>

using namespace npu;

static Matrix weights(int rows,int cols,int seed) {
    Matrix w(rows,std::vector<int8_t>(cols));
    for (int i=0;i<rows;++i) for (int j=0;j<cols;++j)
        w[i][j]=(i*7+j*3+i*j+seed)%9-4;
    return w;
}

static void show(const char* label,const Matrix& x) {
    std::cout << label;
    for (auto& row:x) for (int v:row) std::cout << ' ' << v;
    std::cout << '\n';
}

static Matrix attention(const Matrix& q,const Matrix& k,const Matrix& v) {
    Matrix out=q;
    for (size_t i=0;i<q.size();++i) {
        std::vector<double> scores(i+1);
        for (size_t j=0;j<=i;++j) for (size_t d=0;d<4;++d)
            scores[j]+=q[i][d]*k[j][d]/2.;
        double peak=*std::max_element(scores.begin(),scores.end()), total=0;
        for (double& s:scores) { s=std::exp(s-peak); total+=s; }
        for (size_t d=0;d<4;++d) {
            double value=0;
            for (size_t j=0;j<=i;++j) value+=scores[j]*v[j][d];
            out[i][d]=std::nearbyint(value/total);
        }
    }
    return out;
}

int main() {
    Runtime rt;
    Matrix x={{1,3,-2,4},{-2,1,1,2},{4,3,-1,0}};
    auto linear=[&](const Matrix& a,int width,int seed) {
        return rt.project(a,weights(a.front().size(),width,seed),std::vector<int32_t>(width),2);
    };
    auto q=linear(x,4,0), k=linear(x,4,1), v=linear(x,4,2);
    show("q",q); show("k",k); show("v",v);
    auto h=linear(attention(q,k,v),4,3);
    for (size_t i=0;i<x.size();++i) for (int j=0;j<4;++j) h[i][j]+=x[i][j];
    show("residual",h);
    auto ff=linear(h,9,4);
    for (auto& row:ff) for (auto& y:row) y=std::max<int8_t>(0,y);
    show("relu",ff);
    auto out=linear(ff,4,5);
    for (size_t i=0;i<h.size();++i) for (int j=0;j<4;++j) out[i][j]+=h[i][j];
    show("output",out);
    std::cerr << rt.submissions << " projections, " << rt.cycles << " device cycles\n";
}
