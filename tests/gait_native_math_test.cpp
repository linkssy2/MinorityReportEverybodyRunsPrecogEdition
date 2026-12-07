#include "cpu/x86_ops.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line%d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
template<class T>void W(uint32_t at,T value){CHECK(at+sizeof(value)<=guest.size());std::memcpy(guest.data()+at,&value,sizeof(value));}
template<class T>T R(uint32_t at){T value;CHECK(at+sizeof(value)<=guest.size());std::memcpy(&value,guest.data()+at,sizeof(value));return value;}
#include "../analysis/gait_native_math_fixture.inc"
using Matrix=std::array<double,16>;
using Packed=std::array<float,16>;
using Quaternion=std::array<float,4>;
using Vec=std::array<double,3>;
constexpr uint32_t stack=0x5000,input=0x10000,right=0x11000,output=0x12000;
double maximum_error=0;
X86Context Context(){X86Context c{};c.esp=stack;c.fcw=0x27f;c.ebx=0x12345;c.ebp=0x23456;c.esi=0x34567;c.edi=0x45678;W(stack,0xfffffff0u);W(output+64,0x76543210u);return c;}
void Returned(const X86Context& c,unsigned args){CHECK(c.esp==stack+4+args*4&&c.top==0&&c.fcw==0x27f);CHECK(c.ebx==0x12345&&c.ebp==0x23456&&c.esi==0x34567&&c.edi==0x45678);CHECK(R<uint32_t>(output+64)==0x76543210u);}
Vec Cross(Vec a,Vec b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
Matrix ColumnQuaternion(Quaternion q){
    // Independent vector-rotation identity, conjugating native xyz for columns.
    Matrix m{};Vec imaginary={-q[1],-q[2],-q[3]};
    for(unsigned axis=0;axis<3;++axis){Vec v{};v[axis]=1;auto cross=Cross(imaginary,v),twice=Cross(imaginary,cross);for(unsigned row=0;row<3;++row)m[row*4+axis]=v[row]+2*q[0]*cross[row]+2*twice[row];}
    m[15]=1;return m;
}
Matrix Column(const Packed& p){Matrix m{};for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)m[r*4+c]=p[c*4+r];return m;}
Matrix Multiply(const Matrix& a,const Matrix& b){Matrix m{};for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)for(unsigned k=0;k<4;++k)m[r*4+c]+=a[r*4+k]*b[k*4+c];return m;}
void Compare(const Packed& native,const Matrix& expected,double limit=3e-5){for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c){double e=std::abs(native[c*4+r]-expected[r*4+c]);maximum_error=std::max(maximum_error,e);CHECK(e<limit);}}
Packed NativeQuaternion(Quaternion q){auto c=Context();W(input,q);c.ecx=input;W(stack+4,output);sub_001D4F80(c,guest.data());Returned(c,1);CHECK(R<Quaternion>(input)==q);return R<Packed>(output);}
Packed NativeMultiply(const Packed& local,const Packed& parent){auto c=Context();W(input,local);W(right,parent);c.ecx=input;W(stack+4,output);W(stack+8,right);sub_000B01F0(c,guest.data());Returned(c,2);CHECK(R<Packed>(input)==local&&R<Packed>(right)==parent);return R<Packed>(output);}
Quaternion Unit(float w,float x,float y,float z){double n=std::sqrt(double(w)*w+double(x)*x+double(y)*y+double(z)*z);return {float(w/n),float(x/n),float(y/n),float(z/n)};}
int main(){
    NativeConstants();
    for(unsigned i=0;i<2048;++i){auto q=Unit(std::sin(i*.17f)+.0001f,std::cos(i*.11f),std::sin(i*.13f),std::cos(i*.19f));Compare(NativeQuaternion(q),ColumnQuaternion(q));
        std::array<int16_t,4> packed{};for(unsigned k=0;k<4;++k)packed[k]=int16_t(std::round(q[k]*32767.f));
        auto c=Context();W(input,packed);W(stack+4,input);W(stack+8,output);sub_00132190(c,guest.data());Returned(c,0);auto decoded=R<Quaternion>(output);
        for(unsigned k=0;k<4;++k)CHECK(decoded[k]==float(packed[k])*R<float>(0x28b43c));
        Compare(NativeQuaternion(decoded),ColumnQuaternion(decoded));
    }
    // Known sign and composition-order negative controls discriminate a transpose.
    auto turn=NativeQuaternion(Unit(1,0,1,0));CHECK(turn[2]>.99999f&&turn[8]<-.99999f);
    auto local=turn,parent=NativeQuaternion(Unit(1,1,0,0));local[12]=1;parent[13]=2;
    auto correct=NativeMultiply(local,parent);Compare(correct,Multiply(Column(parent),Column(local)));
    auto wrong=Multiply(Column(local),Column(parent));double wrong_error=0;for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)wrong_error=std::max(wrong_error,std::abs(correct[c*4+r]-wrong[r*4+c]));CHECK(wrong_error>.9);
    for(unsigned sample=0;sample<65;++sample){
        std::array<Packed,59> native{};std::array<Matrix,59> expected{};
        for(unsigned bone=0;bone<59;++bone){Packed pose{};std::memcpy(pose.data(),rest[bone],64);Matrix column=Column(pose);
            if(sample){auto q=Unit(std::sin(sample*.11f+bone*.2f),std::cos(sample*.3f+bone*.7f),std::sin(sample*.23f+bone*.13f),std::cos(sample*.17f+bone*.31f));pose=NativeQuaternion(q);column=ColumnQuaternion(q);for(unsigned k=0;k<3;++k){pose[12+k]=rest[bone][12+k];column[k*4+3]=rest[bone][12+k];}}
            const int parent_index=parents[bone];CHECK(parent_index<int(bone));
            native[bone]=parent_index<0?pose:NativeMultiply(pose,native[parent_index]);expected[bone]=parent_index<0?column:Multiply(expected[parent_index],column);Compare(native[bone],expected[bone]);
        }
    }
    std::printf("PASS native1321902048 packed decodes and4096 quaternion matrices; native1D4F80/B01F0 parity across3835 EBF hierarchy nodes; sign/order negative controls; maxmatrixerror=%.9g; stack/callee/input guards.\n",maximum_error);
    std::puts("LIMIT: mathematical FK parity only. Candidate animation sampler, foot contact, loop, rendering and runtime ownership are checked separately.");
}
