// Shared ownership and relocated clip metadata; native evaluation keys are separate.
constexpr uint32_t jump_registry=0x140000,jump_database=0x142000,jump_groups=0x142100,
    jump_rows=0x142200,jump_names=0x142500,jump_name=0x143000,jump_command=0x144000,
    jump_clip=0x145000,jump_clip2=0x145100;
void JumpMetadata(uint32_t clip,bool constant=false){
    const auto t=clip+0x60,r=clip+0x80,k=clip+0xa0;
    W(clip+0x30,std::array<uint8_t,32>{0xff,0xff,0xff,0xff});W(clip+0x58,t);W(clip+0x10,1.f);
    W(t+4,constant?0x81u:1u);W(t+12,r);
    if(constant)W(r,std::array<int16_t,4>{32767,0,0,0});
    else {W(r,2u);W(r+4,k);W(k,0.f);W(k+12,1.f);W(k+4,std::array<int16_t,4>{32767,0,0,0});W(k+16,std::array<int16_t,4>{32767,0,0,0});}
}
void JumpPair(uint32_t active_tree,uint32_t active_node,uint16_t command_flags=4){
    jump_launch={};forward_run={};
    W(0x2db9f8,jump_registry);W(jump_registry+0xa0,hero);W(jump_registry+0xa4,8u);W(hero+0x134,0x10001u);
    W(body+0x30,4u);W(body+0x44,state);W(state,0x28ce80u);W(state+4,4u);W(state+0x10,0u);W(state+0x14,uint32_t(command_flags));
    W(body,jump_command+4);W(jump_command+4,body+4);W(jump_command,0x287510u);W(jump_command+12,4u);
    W(jump_command+0x1c,command_flags);W(jump_command+0x20,0u);W(jump_command+0x24,0u);
    W(jump_command+0x10,MoveVector{0,0,-1});W(jump_command+0x34,MoveVector{1.2f,9.f,-3.4f});
    W(body+0xf4,jump_database);W(jump_database+0x10,1u);W(jump_database+0x14,jump_groups);W(jump_database+12,jump_names);
    W(jump_groups,4u);W(jump_groups+12,int16_t(std::size(jump_clips)));W(jump_groups+16,jump_rows);
    for(unsigned i=0;i<std::size(jump_clips);++i){
        W(jump_rows+28*i,uint16_t(i));W(jump_rows+28*i+8,0u);W(jump_names+4*i,jump_name+64*i);
        std::memcpy(guest.data()+jump_name+64*i+4,jump_clips[i],std::strlen(jump_clips[i])+1);
    }
    W(hero+0x10,1u);W(hero+0x108,int16_t(-1));W(hero+0xa0,0x9000u);W(0x9000,active_tree);
    W(active_tree+4,uint16_t(0x1010));W(active_tree+8,hero);W(active_tree+0x44,jump_name);W(active_tree+0x48,jump_clip);
    W(active_tree+0x74,0x9100u);W(active_tree+0x78,0x9104u);W(0x9100,active_node);W(active_node+8,hero);
    JumpMetadata(jump_clip);JumpMetadata(jump_clip2,true);
}
X86Context CaptureJump(){
    auto c=Context();c.ebx=hero;c.esi=state;c.edi=jump_command;c.ebp=state+0x14;
    const auto old=guest;const auto cpu=c;MinorityShoulderJumpCapture(c,guest.data());
    CHECK(guest==old&&std::memcmp(&cpu,&c,sizeof(c))==0);return c;
}
