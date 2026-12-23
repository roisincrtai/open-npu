// One pre-normalized transformer block. Small deterministic profiles exercise
// both causal token prediction and bidirectional image-patch classification.
#include "inference.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

using namespace npu;
using Row=std::vector<int8_t>;

static int8_t round8(double x) { return std::clamp(std::nearbyint(x),-128.,127.); }

static Matrix normalize(Matrix input) {
    for (auto& row:input) {
        double mean=std::accumulate(row.begin(),row.end(),0.)/row.size();
        double v=0;
        for (auto x:row) v+=(x-mean)*(x-mean);
        for (auto& x:row) x=round8(8*(x-mean)/std::sqrt(v/row.size()+1e-5));
    }
    return input;
}

static Matrix add(Matrix a,const Matrix& b) {
    for (size_t i=0;i<a.size();++i) for (size_t j=0;j<a[i].size();++j)
        a[i][j]=round8(a[i][j]+b[i][j]);
    return a;
}

static Matrix attend(const Matrix& q,const Matrix& k,const Matrix& v,bool causal) {
    Matrix result(q.size(),Row(8));
    for (size_t i=0;i<q.size();++i) for (int h:{0,4}) {
        std::vector<double> p(causal ? i+1 : q.size());
        for (size_t j=0;j<p.size();++j) for (int d=h;d<h+4;++d)
            p[j]+=q[i][d]*k[j][d]/128.;
        double peak=*std::max_element(p.begin(),p.end()), total=0;
        for (double& x:p) { x=std::exp(x-peak); total+=x; }
        for (int d=h;d<h+4;++d) {
            double value=0;
            for (size_t j=0;j<p.size();++j) value+=p[j]*v[j][d];
            result[i][d]=round8(value/total);
        }
    }
    return result;
}

int main() {
    for (bool causal:{false,true}) {
        Runtime rt;
        auto linear=[&](const Matrix& input,int cols,int seed) {
            Matrix w(input.front().size(),Row(cols));
            for (int i=0;i<int(w.size());++i) for (int j=0;j<cols;++j)
                w[i][j]=(13*i+7*j+5*i*j+seed)%11-5;
            return rt.project(input,w,std::vector<int32_t>(cols),3);
        };
        Matrix x;
        if (causal) {
            for (int id:{2,5,1,7}) {
                Row embedding;
                for (int j=0;j<8;++j) embedding.push_back((id*(j+3)+j)%17-8);
                x.push_back(embedding);
            }
        } else {
            // Four 2x2 patches of a grayscale 4x4 image in row-major order.
            x=linear({{-8,-7,-4,-3},{-6,-5,-2,-1},{0,1,4,5},{2,3,6,7}},8,10);
            x.insert(x.begin(),Row(8,1));
        }
        for (int i=0;i<int(x.size());++i) for (int j=0;j<8;++j) x[i][j]+=(i+j)%5-2;
        auto z=normalize(x);
        auto context=attend(linear(z,8,1),linear(z,8,2),linear(z,8,3),causal);
        auto h=add(x,linear(context,8,4));
        auto ff=linear(normalize(h),32,5);
        for (auto& row:ff) for (auto& a:row) {
            double t=a/8.;
            a=round8(a*.5*(1+std::tanh(.7978845608028654*(t+.044715*t*t*t))));
        }
        auto output=normalize(add(h,linear(ff,8,6)));
        auto logits=linear({causal ? output.back() : output.front()},causal ? 17 : 5,7);
        std::cout << (causal ? "GPT-2" : "ViT");
        for (auto matrix:{context,h,output,logits})
            for (auto& row:matrix) for (int value:row) std::cout << ' ' << value;
        std::cout << '\n';
    }
}
