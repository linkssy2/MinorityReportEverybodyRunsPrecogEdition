#include "cpu/x86_ops.h"
#include "../sdk/runtime/xdk/crt_math.cpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line%d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
template<class T>void W(uint32_t a,T v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;CHECK(a+sizeof(v)<=guest.size());std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
using Vec=std::array<float,3>;using Quat=std::array<float,4>;using Mat=std::array<float,16>;
constexpr uint32_t stack=0x30000,raw=0x100000,cache=0x40000,channel=0x40100,header=0x40200,clock_at=0x40300,output=0x40400,matrix_at=0x40500,parent_at=0x40600;
unsigned quaternion_calls=0,vector_calls=0;
void x86_icall(X86Context&,uint8_t*,uint32_t){CHECK(false);}
#ifndef MR_GAIT_NATIVE_FIXTURE
#define MR_GAIT_NATIVE_FIXTURE "../analysis/directional_gait_native_fixture.inc"
#endif
#include MR_GAIT_NATIVE_FIXTURE
X86Context Context(){X86Context c{};c.esp=stack;c.fcw=0x27f;c.ebx=0x123456;c.ebp=0x234567;c.esi=0x345678;c.edi=0x456789;return c;}
void Push(X86Context& c,uint32_t v){c.esp-=4;W(c.esp,v);}
void Returned(const X86Context& c){CHECK(c.esp==stack&&c.top==0&&c.fcw==0x27f);CHECK(c.ebx==0x123456&&c.ebp==0x234567&&c.esi==0x345678&&c.edi==0x456789);}
void LoadOriginal(){std::ifstream f("assets/default.xbe",std::ios::binary);CHECK(f.good());std::vector<uint8_t>d((std::istreambuf_iterator<char>(f)),{});auto u=[&](size_t a){uint32_t v;std::memcpy(&v,d.data()+a,4);return v;};for(unsigned i=0;i<u(0x11c);++i){auto a=u(0x120)-u(0x104)+56*i;CHECK(u(a+4)+u(a+16)<=guest.size());std::memcpy(guest.data()+u(a+4),d.data()+u(a+12),u(a+16));}W(0x2dbc08,0x5000u);W(0x50a4,1.f);W(0x2efd68,0u);}
float Length(Vec v){return std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);}
Vec Sub(Vec a,Vec b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
Vec Pos(Mat m){return {m[12],m[13],m[14]};}
float Distance(Vec a,Vec b){return Length(Sub(a,b));}
void Time(float t,float duration){W(clock_at,t);W(clock_at+4,1.f/60);W(clock_at+8,duration);W(clock_at+12,1.f);W(clock_at+16,0u);}
uint32_t Lower(uint32_t data,unsigned step,float time){unsigned n=R<uint32_t>(data),i=0;CHECK(n&&n<256);while(i+1<n&&R<float>(data+8+(i+1)*step)<=time)++i;return data+8+i*step;}
Quat Quaternion(uint32_t track){
    auto c=Context();const auto q=raw+R<uint32_t>(track+12);CHECK(q>raw);const auto before=R<std::array<uint32_t,5>>(clock_at);
    if(R<uint32_t>(track+4)&128){Push(c,output);Push(c,q);Push(c,0xfffffff0);sub_00132190(c,guest.data());c.esp+=8;}
    else{W(cache+4,uint16_t(0x1000));W(cache+12,channel);W(channel+8,header);W(channel+12,Lower(q,12,R<float>(clock_at)));W(header,R<uint32_t>(q));W(header+4,q+8);c.ecx=cache;Push(c,output);Push(c,clock_at);Push(c,0xfffffff0);sub_00132320(c,guest.data());}
    Returned(c);CHECK((R<std::array<uint32_t,5>>(clock_at)==before));++quaternion_calls;auto result=R<Quat>(output);float n=0;for(float v:result){CHECK(std::isfinite(v));n+=v*v;}CHECK(std::abs(n-1)<.0003f);return result;
}
Vec Position(uint32_t track){
    const auto p=raw+R<uint32_t>(track+8);CHECK(p>raw);if(R<uint32_t>(track+4)&128)return R<Vec>(p);
    auto c=Context();const auto before=R<std::array<uint32_t,5>>(clock_at);W(channel+8,header);W(channel+12,Lower(p,16,R<float>(clock_at)));W(header,R<uint32_t>(p));W(header+4,p+8);
    c.ecx=channel;Push(c,output);Push(c,clock_at);Push(c,0xfffffff0);sub_001338D0(c,guest.data());Returned(c);CHECK((R<std::array<uint32_t,5>>(clock_at)==before));++vector_calls;return R<Vec>(output);
}
Mat Matrix(Quat q,Vec p){auto c=Context();W(output,q);c.ecx=output;Push(c,matrix_at);Push(c,0xfffffff0);sub_001D4F80(c,guest.data());Returned(c);auto m=R<Mat>(matrix_at);for(unsigned k=0;k<3;++k)m[12+k]=p[k];return m;}
Mat Multiply(Mat local,Mat parent){auto c=Context();W(matrix_at,local);W(parent_at,parent);c.ecx=matrix_at;Push(c,parent_at);Push(c,output);Push(c,0xfffffff0);sub_000B01F0(c,guest.data());Returned(c);return R<Mat>(output);}
using Skeleton=std::array<Mat,59>;
std::array<Quat,59> local_quaternions{};
Skeleton Sample(unsigned clip,float phase){
    const auto& d=clips[clip];std::memcpy(guest.data()+raw,d.data,d.size);Time(phase*R<float>(raw+16),R<float>(raw+16));Skeleton world{};
    for(unsigned bone=0;bone<59;++bone){Mat local{};std::memcpy(local.data(),rest[bone],64);auto p=Pos(local);const auto at=d.tracks[bone];
        if(bone==0){local={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};}
        else if(at){auto t=raw+at;if(R<uint32_t>(t+8))p=Position(t);if(R<uint32_t>(t+12)){local_quaternions[bone]=Quaternion(t);local=Matrix(local_quaternions[bone],p);}else for(unsigned k=0;k<3;++k)local[12+k]=p[k];}
        world[bone]=parents[bone]<0?local:Multiply(local,world[parents[bone]]);for(float v:world[bone])CHECK(std::isfinite(v));
    }return world;
}
Vec Root(unsigned clip,float phase){const auto& d=clips[clip];std::memcpy(guest.data()+raw,d.data,d.size);Time(phase*R<float>(raw+16),R<float>(raw+16));return Position(raw+d.tracks[0]);}
struct Metrics{float span[2]{},reach=0,limb_error=0,loop=0,packing=0,armed_rotation=0,angular_step=0;};
Metrics Measure(unsigned clip,const std::vector<float>& oracle){
    Metrics m;std::array<std::vector<Vec>,2> contact;auto first=Sample(clip,0),last=Sample(clip,1);
    for(unsigned b=1;b<59;++b)m.loop=std::max(m.loop,Distance(Pos(first[b]),Pos(last[b])));
    std::array<Quat,59> previous{};
    for(unsigned frame=0;frame<=240;++frame){float phase=frame/240.f;auto pose=Sample(clip,phase);auto root=Root(clip,phase);
        for(const auto* leg:{l_leg,r_leg})for(unsigned n=0;n<4;++n){unsigned b=leg[n];const auto q=local_quaternions[b];if(frame){double dot=0,aa=0,bb=0;for(unsigned k=0;k<4;++k){dot+=q[k]*previous[b][k];aa+=q[k]*q[k];bb+=previous[b][k]*previous[b][k];}m.angular_step=std::max(m.angular_step,float(2*std::acos(std::min(1.,std::abs(dot)/std::sqrt(aa*bb)))*180/3.141592653589793));}previous[b]=q;}
        for(unsigned side=0;side<2;++side){const auto* leg=side?l_leg:r_leg;auto hip=Pos(pose[leg[0]]),knee=Pos(pose[leg[1]]),ankle=Pos(pose[leg[2]]),toe=Pos(pose[leg[3]]);
            float a=Length({rest[leg[1]][12],rest[leg[1]][13],rest[leg[1]][14]}),b=Length({rest[leg[2]][12],rest[leg[2]][13],rest[leg[2]][14]});
            m.limb_error=std::max({m.limb_error,std::abs(Distance(hip,knee)-a),std::abs(Distance(knee,ankle)-b)});m.reach=std::max(m.reach,Distance(hip,ankle)/(a+b));CHECK(Distance(hip,ankle)>std::abs(a-b)-.001f);
            if((!side&&frame>=48&&frame<=92)||(side&&frame>=168&&frame<=212)){for(unsigned k=0;k<3;++k)toe[k]+=root[k];contact[side].push_back(toe);}
        }
        if(clip>=4&&clip<8){auto authored=Sample(8+clip%4,phase);for(unsigned bone: {spine2,hands[0],hands[1]})for(unsigned k=0;k<12;++k)if(k%4!=3)m.armed_rotation=std::max(m.armed_rotation,std::abs(pose[bone][k]-authored[bone][k]));}
    }
    if(clip<8&&clip%4)for(unsigned key=0;key<key_count;++key){auto pose=Sample(clip,float(key)/(key_count-1));for(const auto* leg:{l_leg,r_leg})for(unsigned n=0;n<4;++n){unsigned b=leg[n];Vec ideal{};for(unsigned k=0;k<3;++k)ideal[k]=oracle[((clip*key_count+key)*59+b)*3+k];m.packing=std::max(m.packing,Distance(Pos(pose[b]),ideal));}}
    for(unsigned side=0;side<2;++side)for(auto a:contact[side])for(auto b:contact[side])m.span[side]=std::max(m.span[side],Distance(a,b));return m;
}
void Clocks(){
    for(unsigned clip=0;clip<8;++clip)for(unsigned fps:{30,60,90,120,144,165,240,500}){std::memcpy(guest.data()+raw,clips[clip].data,clips[clip].size);float duration=R<float>(raw+16),time=0,travel=0;Time(0,duration);W(clock_at+16,4u);W(clock_at+20,int16_t(-1));
        for(unsigned frame=0;frame<fps*2;++frame){const auto previous=Position(raw+clips[clip].tracks[0]);auto c=Context();c.ecx=clock_at;uint32_t dt;float seconds=1.f/fps;std::memcpy(&dt,&seconds,4);Push(c,dt);Push(c,0xfffffff0);sub_0010F7E0(c,guest.data());Returned(c);CHECK(R<float>(clock_at+4)==seconds&&R<float>(clock_at+12)==1.f);float next=R<float>(clock_at);auto current=Position(raw+clips[clip].tracks[0]);
            if(next<time){auto saved=R<std::array<uint32_t,6>>(clock_at);W(clock_at,0.f);auto start=Position(raw+clips[clip].tracks[0]);W(clock_at,duration);auto end=Position(raw+clips[clip].tracks[0]);W(clock_at,saved);travel+=Distance(previous,end)+Distance(start,current);}else travel+=Distance(previous,current);time=next;
        }CHECK(std::abs(travel-2*5.758424675f)<.0001f);std::printf("clock clip%u %uHz travel=%.8f rate=1\n",clip,fps,travel);
    }
}
#ifndef MR_GAIT_TEST_NO_MAIN
int main(){LoadOriginal();std::ifstream f("analysis/directional-gait-ideal-key-positions.bin",std::ios::binary);CHECK(f.good());std::vector<float>oracle(8*key_count*59*3);f.read(reinterpret_cast<char*>(oracle.data()),oracle.size()*4);CHECK(f.gcount()==std::streamsize(oracle.size()*4));
    auto donor=Measure(12,oracle);std::printf("original donor native stance span R=%.8f L=%.8f\n",donor.span[0],donor.span[1]);std::FILE* report=std::fopen("analysis/directional-gait-native-metrics.json","w");CHECK(report);std::fprintf(report,"{\"units\":\"game units\",\"donor_span\":[%.9g,%.9g],\"variants\":[",donor.span[0],donor.span[1]);
    for(unsigned clip=0;clip<8;++clip){auto m=Measure(clip,oracle);std::printf("clip%u span R=%.8f L=%.8f reach=%.8f limb=%.8f loop=%.8f packing=%.8f armed_rotation=%.8f angular_step=%.5f\n",clip,m.span[0],m.span[1],m.reach,m.limb_error,m.loop,m.packing,m.armed_rotation,m.angular_step);
        CHECK(m.reach<1.001f&&m.limb_error<.001f&&m.loop<.005f&&m.packing<.006f);if(clip%4)CHECK(m.span[0]<.075f&&m.span[1]<.075f&&m.angular_step<6.f);if(clip>=4)CHECK(m.armed_rotation<.015f);
        std::fprintf(report,"%s{\"clip\":%u,\"span\":[%.9g,%.9g],\"reach\":%.9g,\"limb_error\":%.9g,\"loop\":%.9g,\"packing\":%.9g,\"armed_rotation\":%.9g,\"angular_step_degrees\":%.9g}",clip?",":"",clip,m.span[0],m.span[1],m.reach,m.limb_error,m.loop,m.packing,m.armed_rotation,m.angular_step);
    }std::fputs("]}\n",report);std::fclose(report);Clocks();
    std::ofstream preview("analysis/directional-gait-native-positions.bin",std::ios::binary);CHECK(preview.good());for(unsigned clip=0;clip<8;++clip)for(unsigned frame=0;frame<=240;++frame){auto pose=Sample(clip,frame/240.f);for(auto matrix:pose){auto p=Pos(matrix);preview.write(reinterpret_cast<char*>(p.data()),12);}}CHECK(preview.good());
    std::printf("PASS native packed sampler/FK: %u quaternion calls, %u vector calls; 8 variants, 240 intervals, key packing/contact/reach/loop, armed orientation, 30/60Hz root-clock travel.\n",quaternion_calls,vector_calls);std::puts("LIMIT: resource/cache setup controlled; visible naturalness and actual gameplay acceptance remain unverified.");
}
#endif

