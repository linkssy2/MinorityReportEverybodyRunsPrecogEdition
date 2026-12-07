#define MR_GAIT_TEST_NO_MAIN
#define MR_GAIT_NATIVE_FIXTURE "../analysis/reload_pose_native_fixture.inc"
#include "directional_gait_test.cpp"
int main(){
    LoadOriginal();std::ifstream f("analysis/ammo-holster-20261119/reload-ideal-key-positions.bin",std::ios::binary);CHECK(f.good());
    std::vector<float> oracle(5*key_count*59*3);f.read(reinterpret_cast<char*>(oracle.data()),oracle.size()*4);CHECK(f.gcount()==std::streamsize(oracle.size()*4));
    std::ofstream preview("analysis/ammo-holster-20261119/reload-native-positions.bin",std::ios::binary);CHECK(preview.good());
    for(unsigned clip=0;clip<10;++clip){
        float reach=0,limb=0,step=0,packing=0;std::array<Quat,59> previous{};
        for(unsigned frame=0;frame<=240;++frame){auto p=Sample(clip,frame/240.f);
            for(auto matrix:p){auto v=Pos(matrix);preview.write(reinterpret_cast<char*>(v.data()),12);}
            for(const auto& arm:arms){const auto shoulder=Pos(p[arm[1]]),elbow=Pos(p[arm[2]]),hand=Pos(p[arm[3]]);
                const float a=Length({rest[arm[2]][12],rest[arm[2]][13],rest[arm[2]][14]}),b=Length({rest[arm[3]][12],rest[arm[3]][13],rest[arm[3]][14]});
                reach=std::max(reach,Distance(shoulder,hand)/(a+b));limb=std::max({limb,std::abs(Distance(shoulder,elbow)-a),std::abs(Distance(elbow,hand)-b)});
                for(unsigned bone:arm){auto q=local_quaternions[bone];if(frame){double d=0,aa=0,bb=0;for(unsigned k=0;k<4;++k){d+=q[k]*previous[bone][k];aa+=q[k]*q[k];bb+=previous[bone][k]*previous[bone][k];}step=std::max(step,float(2*std::acos(std::min(1.,std::abs(d)/std::sqrt(aa*bb)))*180/3.141592653589793));}previous[bone]=q;}
            }
        }
        if(clip<5)for(unsigned key=0;key<key_count;++key){auto pose=Sample(clip,float(key)/(key_count-1));for(const auto& arm:arms)for(unsigned bone:arm){Vec expected{};for(unsigned k=0;k<3;++k)expected[k]=oracle[((clip*key_count+key)*59+bone)*3+k];packing=std::max(packing,Distance(Pos(pose[bone]),expected));}}
        std::printf("clip%u native reach=%.6f limb_error=%.6f max_adjacent_rotation=%.5f packing=%.6f\n",clip,reach,limb,step,packing);
        CHECK(reach<1.001f&&limb<.001f);if(clip<5)CHECK(step<6.f&&packing<.003f);
    }
    CHECK(preview.good());std::puts("PASS5 manual/5 original native packed reload samples,240 intervals; actual matrices/hierarchy, reach, bone lengths, temporal continuity and key-position oracle");
    std::puts("LIMIT: lower stance fixed; native aim/weapon overlay, skinning and in-game appearance are separate acceptance boundaries.");
}
