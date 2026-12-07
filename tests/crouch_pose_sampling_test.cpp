#define MR_GAIT_TEST_NO_MAIN
#define MR_GAIT_NATIVE_FIXTURE "../analysis/crouch_pose_native_fixture.inc"
#include "directional_gait_test.cpp"
Skeleton Local(unsigned clip,float phase){
    const auto& d=clips[clip];std::memcpy(guest.data()+raw,d.data,d.size);Time(phase*R<float>(raw+16),R<float>(raw+16));Skeleton pose{};
    for(unsigned bone=0;bone<59;++bone){Mat local{};std::memcpy(local.data(),rest[bone],64);auto p=Pos(local);const auto at=d.tracks[bone];
        if(bone==0)local={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        else if(at){auto t=raw+at;if(R<uint32_t>(t+8))p=Position(t);if(R<uint32_t>(t+12))local=Matrix(Quaternion(t),p);else for(unsigned k=0;k<3;++k)local[12+k]=p[k];}
        pose[bone]=local;
    }return pose;
}
float Yaw(Mat m){return std::atan2(-m[8],-m[10])*180/3.14159265359f;}
int main(){
    LoadOriginal();std::ofstream local_file("analysis/gun-controls-replay-20261119/crouch-native-local-poses.bin",std::ios::binary);CHECK(local_file.good());
    for(unsigned i=0;i<34;++i)for(float phase:{0.f,.25f,.5f,.75f,1.f}){const auto p=Local(i,phase);local_file.write(reinterpret_cast<const char*>(p.data()),sizeof(p));}
    CHECK(local_file.good());
    float maximum_upper=0,original_difference=0,maximum_step=0;
    for(unsigned i=0;i<16;++i){Skeleton previous{};
        for(unsigned f=0;f<=120;++f){const float phase=f/120.f;const auto candidate=Sample(i,phase),original=Sample(i+16,phase),idle=Sample(32+i/8,phase);
            const auto a=Local(i,phase),b=Local(i+16,phase);
            for(unsigned bone:{0u,pelvis,l_leg[0],l_leg[1],l_leg[2],l_leg[3],r_leg[0],r_leg[1],r_leg[2],r_leg[3]})CHECK(!std::memcmp(&candidate[bone],&original[bone],64));
            for(unsigned bone=0;bone<59;++bone)for(unsigned axis=12;axis<15;++axis)CHECK(a[bone][axis]==b[bone][axis]);
            for(unsigned bone:{spine2,hands[0],hands[1]})for(unsigned k=0;k<12;++k)if(k%4!=3)maximum_upper=std::max(maximum_upper,std::abs(candidate[bone][k]-idle[bone][k]));
            original_difference=std::max(original_difference,std::abs(Yaw(original[spine2])-Yaw(idle[spine2])));
            if(f)maximum_step=std::max(maximum_step,std::abs(Yaw(candidate[spine2])-Yaw(previous[spine2])));
            previous=candidate;
        }
        std::printf("crouch clip%u PASS original lower geometry, all translations, matching idle upper basis\n",i);
    }
    std::printf("upper_matrix_error=%.7f original_torso_difference_deg=%.5f adjacent_step_deg=%.5f\n",maximum_upper,original_difference,maximum_step);
    CHECK(maximum_upper<.02f&&original_difference>60.f&&maximum_step<2.f);
    std::puts("PASS16 private native packed crouch poses: original pelvis/legs and translations, matching firearm idle upper basis, continuous120-interval samples;34x5 native local poses exported for original gun-solver fixture.");
    std::puts("LIMIT: runtime selection and final procedural aiming are separate connected fixtures; skinning and perceived feel remain live acceptance.");
}

