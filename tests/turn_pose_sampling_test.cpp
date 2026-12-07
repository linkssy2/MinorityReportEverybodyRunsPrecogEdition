#define MR_GAIT_TEST_NO_MAIN
#define MR_GAIT_NATIVE_FIXTURE "../analysis/turn_pose_native_fixture.inc"
#include "directional_gait_test.cpp"

float Angle(Quat a,Quat b){double d=0,aa=0,bb=0;for(unsigned i=0;i<4;++i){d+=a[i]*b[i];aa+=a[i]*a[i];bb+=b[i]*b[i];}return float(2*std::acos(std::min(1.,std::abs(d)/std::sqrt(aa*bb)))*180/3.141592653589793);}
bool LowerBone(unsigned b){for(const auto* leg:{l_leg,r_leg})for(unsigned j=0;j<4;++j)if(b==leg[j])return true;return false;}
// Exact stored timestamps separate quantization from native1D5780's small-angle
// shortcut, which can retain the previous key even a few float ULPs before this one.
Skeleton SampleTime(unsigned clip,float time){
    const auto& d=clips[clip];std::memcpy(guest.data()+raw,d.data,d.size);Time(time,R<float>(raw+16));Skeleton world{};
    for(unsigned bone=0;bone<59;++bone){Mat local{};std::memcpy(local.data(),rest[bone],64);auto p=Pos(local);const auto at=d.tracks[bone];
        if(bone==0)local={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        else if(at){auto t=raw+at;if(R<uint32_t>(t+8))p=Position(t);if(R<uint32_t>(t+12)){local_quaternions[bone]=Quaternion(t);local=Matrix(local_quaternions[bone],p);}else for(unsigned k=0;k<3;++k)local[12+k]=p[k];}
        world[bone]=parents[bone]<0?local:Multiply(local,world[parents[bone]]);for(float v:world[bone])CHECK(std::isfinite(v));
    }return world;
}
int main(){
    LoadOriginal();std::ifstream f("analysis/live-activation-20261119/turn-ideal-key-positions.bin",std::ios::binary);CHECK(f.good());
    unsigned total_keys=0;for(auto n:turn_keys)total_keys+=n;std::vector<float> oracle(total_keys*59*3);f.read(reinterpret_cast<char*>(oracle.data()),oracle.size()*4);CHECK(f.gcount()==std::streamsize(oracle.size()*4));
    std::ifstream lf("analysis/live-activation-20261119/turn-ideal-local-rotations.bin",std::ios::binary);std::vector<Quat> local_oracle(total_keys*6);lf.read(reinterpret_cast<char*>(local_oracle.data()),local_oracle.size()*sizeof(Quat));CHECK(lf.gcount()==std::streamsize(local_oracle.size()*sizeof(Quat)));
    std::FILE* report=std::fopen("analysis/live-activation-20261119/turn-native-metrics.json","w");CHECK(report);std::fputs("[",report);
    unsigned oracle_key=0;bool failed=false;
    for(unsigned clip=0;clip<36;++clip){
        float reach=0,limb=0,step=0,packing=0,loop=0,original_loop=0,upper=0;float lift[2]{},below[2]{},below_phase[2]{};
        std::array<Quat,59> previous{};const float duration=[](const Clip& c){float v;std::memcpy(&v,c.data+16,4);return v;}(clips[clip]);
        const unsigned frames=unsigned(std::ceil(duration*120));
        for(unsigned frame=0;frame<=frames;++frame){const float phase=float(frame)/frames;auto p=Sample(clip,phase);const auto quaternions=local_quaternions;
            auto original=Sample(36+clip/2,phase);
            for(unsigned b=0;b<59;++b)if(!LowerBone(b))for(unsigned k=0;k<16;++k)upper=std::max(upper,std::abs(p[b][k]-original[b][k]));
            for(unsigned side=0;side<2;++side){const auto* leg=side?r_leg:l_leg;auto hip=Pos(p[leg[0]]),knee=Pos(p[leg[1]]),foot=Pos(p[leg[2]]);
                const float a=Length({rest[leg[1]][12],rest[leg[1]][13],rest[leg[1]][14]}),b=Length({rest[leg[2]][12],rest[leg[2]][13],rest[leg[2]][14]});
                reach=std::max(reach,Distance(hip,foot)/(a+b));limb=std::max({limb,std::abs(Distance(hip,knee)-a),std::abs(Distance(knee,foot)-b)});
                CHECK(Distance(hip,foot)>std::abs(a-b)-.001f);
                lift[side]=std::max(lift[side],foot[1]-Pos(original[leg[2]])[1]);const float dip=Pos(p[leg[3]])[1]-Pos(original[leg[3]])[1];if(dip<below[side]){below[side]=dip;below_phase[side]=phase;}
                for(unsigned j=0;j<3;++j){unsigned bone=leg[j];if(frame)step=std::max(step,Angle(quaternions[bone],previous[bone]));previous[bone]=quaternions[bone];}
            }
        }
        auto first=Sample(clip,0),last=Sample(clip,1),old_first=Sample(36+clip/2,0),old_last=Sample(36+clip/2,1);
        for(const auto* leg:{l_leg,r_leg})for(unsigned j=0;j<4;++j){loop=std::max(loop,Distance(Pos(first[leg[j]]),Pos(last[leg[j]])));original_loop=std::max(original_loop,Distance(Pos(old_first[leg[j]]),Pos(old_last[leg[j]])));}
        // Opposite turn directions lift opposite first feet, then alternate.
        for(unsigned beat=0;beat<2;++beat){float phase=(.16f+.5f*beat)/turn_cycles[clip];auto p=Sample(clip,phase),o=Sample(36+clip/2,phase);
            unsigned active=(clip%2)^beat;const auto* raised=active?r_leg:l_leg;const auto* planted=active?l_leg:r_leg;
            CHECK(Pos(p[raised[2]])[1]-Pos(o[raised[2]])[1]>.045f);
            CHECK(std::abs(Pos(p[planted[2]])[1]-Pos(o[planted[2]])[1])<.01f);
        }
        float rotation_packing=0;unsigned worst_key=0,worst_bone=0,rotation_key=0,rotation_bone=0;Quat worst_q{},ideal_q{};
        for(unsigned key=0;key<turn_keys[clip];++key){uint32_t channel_offset=0;std::memcpy(&channel_offset,clips[clip].data+clips[clip].tracks[l_leg[0]]+12,4);float key_time=0;std::memcpy(&key_time,clips[clip].data+channel_offset+8+key*12,4);auto pose=SampleTime(clip,key_time);unsigned channel_index=0;for(const auto* leg:{l_leg,r_leg})for(unsigned j=0;j<4;++j){unsigned bone=leg[j];Vec expected{};for(unsigned k=0;k<3;++k)expected[k]=oracle[((oracle_key+key)*59+bone)*3+k];const auto error=Distance(Pos(pose[bone]),expected);if(error>packing){packing=error;worst_key=key;worst_bone=bone;}if(j<3){auto ideal=local_oracle[(oracle_key+key)*6+channel_index++];float error=Angle(local_quaternions[bone],ideal);if(error>rotation_packing){rotation_packing=error;rotation_key=key;rotation_bone=bone;worst_q=local_quaternions[bone];ideal_q=ideal;}}}}
        oracle_key+=turn_keys[clip];
        std::printf("clip%u %s %s reach=%.6f limb=%.6f step120Hz=%.5f packing=%.6f loop=%.6f retail_loop=%.6f upper=%.9f lift=(%.5f,%.5f) below=(%.5f,%.5f)\n",clip,turn_names[clip/2],clip%2?"R":"L",reach,limb,step,packing,loop,original_loop,upper,lift[0],lift[1],below[0],below[1]);
        std::printf("  packing rotation=%.6f worst_key=%u bone=%u\n",rotation_packing,worst_key,worst_bone);
        std::fprintf(report,"%s{\"clip\":%u,\"reach\":%.9g,\"limb_error\":%.9g,\"step_degrees_120hz\":%.9g,\"packing_error\":%.9g,\"loop_error\":%.9g,\"original_loop\":%.9g,\"upper_error\":%.9g,\"lift\":[%.9g,%.9g],\"below\":[%.9g,%.9g]}",clip?",":"",clip,reach,limb,step,packing,loop,original_loop,upper,lift[0],lift[1],below[0],below[1]);
        if(!(reach<1.001f&&limb<.001f&&upper==0&&packing<.001f&&step<8.f&&
             loop<original_loop+.005f&&lift[0]>.045f&&lift[1]>.045f&&below[0]>-.005f&&below[1]>-.005f)){
            failed=true;std::printf("FAIL clip%u geometry threshold; below-phase=(%.9f,%.9f); retained full metrics\n",clip,below_phase[0],below_phase[1]);
        }
    }
    std::fputs("]\n",report);std::fclose(report);
    std::ofstream preview("analysis/live-activation-20261119/turn-native-positions.bin",std::ios::binary);CHECK(preview.good());
    for(unsigned clip=0;clip<54;++clip)for(unsigned frame=0;frame<=240;++frame){auto p=Sample(clip,frame/240.f);for(auto matrix:p){auto v=Pos(matrix);preview.write(reinterpret_cast<char*>(v.data()),12);}}CHECK(preview.good());
    preview.close();CHECK(!failed);
    std::printf("PASS36 private/18 retail native packed pivot samplers/FK; %u quaternion/%u vector samples; original core upper matrices, limb reach/length,120Hz continuity, packing, alternating left/right lift and loop comparison\n",quaternion_calls,vector_calls);
    std::puts("LIMIT: facial/accessory scales omitted; actor yaw/world contact, runtime ownership, transitions, skinning and appearance remain separate boundaries.");
}
