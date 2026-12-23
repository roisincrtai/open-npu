#include "netlist.hpp"
#include <cctype>
#include <memory>

namespace fpga {
namespace {
struct Term {
    string op;
    unsigned width;
    Bits value;
    std::shared_ptr<Term> left,right,other;
};
using Expr=std::shared_ptr<Term>;
static int rank(const string& op) {
    static const std::map<string,int> ranks{
        {"||",1},{"&&",2},{"|",3},{"^",4},{"&",5},{"==",6},{"!=",6},
        {"<",7},{">",7},{"<=",7},{">=",7},{"<<",8},{">>",8},
        {"+",9},{"-",9},{"*",10},{"/",10},{"%",10}};
    auto p=ranks.find(op);
    return p==ranks.end()?0:p->second;
}
struct Parser {
    const string& src;
    const Resolve& resolve;
    const Arrays& arrays;
    size_t cursor=0;
    string token;
    void scan() {
        while(cursor<src.size() && isspace((unsigned char)src[cursor])) ++cursor;
        size_t begin=cursor;
        if(cursor==src.size()) {token.clear();return;}
        char ch=src[cursor++];
        if(isalnum((unsigned char)ch)||ch=='_') {
            while(cursor<src.size() && (isalnum((unsigned char)src[cursor]) ||
                  src[cursor]=='_' || src[cursor]=='\'')) ++cursor;
        } else if(rank(src.substr(begin,2)) && begin+1<src.size()) ++cursor;
        token=src.substr(begin,cursor-begin);
    }
    bool take(const string& t) {
        if(token!=t) return false;
        scan();return true;
    }
    void require(const string& t) {
        if(!take(t)) throw std::invalid_argument("expected "+t+" in "+src);
    }
    unsigned number() {
        if(token.empty() || token.find_first_not_of("0123456789")!=string::npos)
            throw std::invalid_argument("constant bit index required");
        auto n=std::stoul(token);scan();
        if(n>=64) throw std::invalid_argument("index outside 64-bit dialect");
        return n;
    }
    Expr parse(int min=1) {
        auto x=std::make_shared<Term>();
        if(take("(")) {x=parse();require(")");}
        else if(token=="!" || token=="~" || token=="-") {
            x->op=token;scan();x->left=parse(11);
            x->width=x->op=="!"?1:x->left->width;
        } else {
            auto word=token;
            if(word.empty()) throw std::invalid_argument("missing operand in "+src);
            scan();
            if(isdigit((unsigned char)word.front())) {
                size_t tick=word.find('\'');
                unsigned width=tick==string::npos?32:std::stoul(word.substr(0,tick));
                auto digits=tick==string::npos?word:word.substr(tick+2);
                int base=tick==string::npos?10:word.at(tick+1)=='h'?16:word.at(tick+1)=='b'?2:10;
                auto value=std::stoull(digits,nullptr,base);
                for(unsigned i=0;i<width;++i) x->value.push_back((value>>i)&1);
            } else {
                x->value=resolve(word);
                if(arrays.count(word)) {
                    require("[");
                    x->op="index";
                    x->left=parse();
                    require("]");
                    x->width=arrays.at(word);
                } else if(take("[")) {
                    unsigned hi=number(),lo=take(":")?number():hi;require("]");
                    if(hi>=x->value.size() || hi<lo) throw std::invalid_argument("bad select");
                    x->value=Bits(x->value.begin()+lo,x->value.begin()+hi+1);
                }
            }
            if(x->op.empty()) x->width=x->value.size();
        }
        while(rank(token)>=min) {
            auto e=std::make_shared<Term>();
            e->left=x;e->op=token;
            int level=rank(token);scan();e->right=parse(level+1);
            e->width=(level<=2 || level==6 || level==7)?1:
                level==8?x->width:std::max(x->width,e->right->width);
            x=e;
        }
        if(min==1 && take("?")) {
            auto e=std::make_shared<Term>();
            e->op="?";e->left=x;e->right=parse();require(":");e->other=parse();
            e->width=std::max(e->right->width,e->other->width);
            x=e;
        }
        return x;
    }
};

struct Lower {
    Netlist& g;
    unsigned any(const Bits& a) {
        unsigned r=0;
        for(auto bit:a) r=g.binary(bit,r,14);
        return r;
    }
    Bits add(Bits a,const Bits& b,unsigned carry=0) {
        for(size_t i=0;i<a.size();++i) {
            auto bit=a[i];
            a[i]=g.gate(bit,b[i],carry,0x96);
            carry=g.gate(bit,b[i],carry,0xe8);
        }
        return a;
    }
    // Restoring unsigned division. The remainder needs one extra bit before
    // subtraction. Reuse the final carry as the next quotient bit.
    Bits divide(const Bits& dividend,Bits divisor,bool modulus) {
        while(!divisor.empty() && divisor.back()==0) divisor.pop_back();
        if(divisor.empty()) throw std::invalid_argument("division by zero");
        divisor.push_back(0);
        for(auto& bit:divisor) bit=g.inv(bit);
        Bits rem(divisor.size()),quotient(dividend.size());
        for(unsigned i=dividend.size();i--;) {
            for(unsigned j=rem.size()-1;j>0;--j) rem[j]=rem[j-1];
            rem[0]=dividend[i];
            unsigned carry=1;
            Bits diff(rem.size());
            for(unsigned j=0;j<rem.size();++j) {
                diff[j]=g.gate(rem[j],divisor[j],carry,0x96);
                carry=g.gate(rem[j],divisor[j],carry,0xe8);
            }
            quotient[i]=carry;
            for(unsigned j=0;j<rem.size();++j) rem[j]=g.mux(carry,diff[j],rem[j]);
        }
        rem.resize(dividend.size());
        return modulus?rem:quotient;
    }
    Bits run(const Expr& x,unsigned context=0) {
        auto& op=x->op;
        unsigned n=std::max(context,x->width);
        if(op.empty()) {auto bits=x->value;bits.resize(n);return bits;}
        if(op=="index") {
            Bits words=x->value,idx=run(x->left);
            for(unsigned bit=0;words.size()>x->width;++bit) {
                unsigned sel=bit<idx.size()?idx[bit]:0;
                for(unsigned j=0;j<words.size()/2;++j) {
                    unsigned lo=(j/x->width)*2*x->width+j%x->width;
                    words[j]=g.mux(sel,words[lo+x->width],words[lo]);
                }
                words.resize(words.size()/2);
            }
            words.resize(n);
            return words;
        }
        if(op=="?") {
            unsigned cond=any(run(x->left));
            auto yes=run(x->right,n),no=run(x->other,n);
            yes.resize(n);no.resize(n);
            for(unsigned i=0;i<n;++i) yes[i]=g.mux(cond,yes[i],no[i]);
            return yes;
        }
        if(op=="!") return {g.inv(any(run(x->left)))};
        if(op=="||" || op=="&&") {
            auto a=any(run(x->left)),b=any(run(x->right));
            return {g.binary(a,b,op=="||"?14:8)};
        }
        if(rank(op)==6 || rank(op)==7) {
            unsigned width=std::max(x->left->width,x->right->width);
            auto a=run(x->left,width),b=run(x->right,width);
            a.resize(width);b.resize(width);
            if(op==">" || op=="<=") a.swap(b);
            unsigned less=0,same=1;
            for(unsigned i=0;i<width;++i) {
                unsigned neq=g.binary(a[i],b[i],6);
                if(rank(op)==6) same=g.binary(same,g.inv(neq),8);
                else less=g.mux(neq,b[i],less);
            }
            return {op=="=="?same:op=="!="?g.inv(same):op=="<"||op==">"?less:g.inv(less)};
        }
        auto a=run(x->left,n);a.resize(n);
        if(!x->right) {
            for(auto& bit:a) bit=g.inv(bit);
            return op=="~"?a:add(a,Bits(n),1);
        }
        if(op=="<<" || op==">>") {
            auto b=run(x->right);
            for(unsigned j=0;j<b.size();++j) if(b[j]) {
                int delta=(j>=6?64:1<<j)*(op=="<<"?-1:1);
                Bits shifted(n);
                for(int i=0;i<int(n);++i) {
                    int src=i+delta;
                    shifted[i]=g.mux(b[j],src>=0&&src<int(n)?a[src]:0,a[i]);
                }
                a.swap(shifted);
            }
            return a;
        }
        auto b=run(x->right,n);b.resize(n);
        if(op=="+") return add(a,b);
        if(op=="-") {
            for(auto& bit:b) bit=g.inv(bit);
            return add(a,b,1);
        }
        if(op=="/" || op=="%") return divide(a,b,op=="%");
        if(op=="*") {
            Bits product(n);
            for(unsigned i=0;i<n;++i) if(b[i]) {
                Bits partial(n);
                for(unsigned j=0;j+i<n;++j) partial[i+j]=g.binary(a[j],b[i],8);
                product=add(product,partial);
            }
            return product;
        }
        for(unsigned i=0;i<n;++i) a[i]=g.binary(a[i],b[i],op=="&"?8:op=="|"?14:6);
        return a;
    }
};
}
Bits expression(Netlist& g,const string& source,unsigned width,const Resolve& resolve,const Arrays& arrays) {
    Parser parser{source,resolve,arrays,0,{}};
    parser.scan();
    auto root=parser.parse();
    if(!parser.token.empty()) throw std::invalid_argument("unsupported expression: "+source);
    Lower lower{g};
    auto bits=lower.run(root,width);
    if(!width) return {lower.any(bits)};
    bits.resize(width);return bits;
}
}
