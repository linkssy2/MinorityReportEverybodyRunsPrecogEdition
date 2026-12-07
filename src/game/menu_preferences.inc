// Included by menu.cpp: uses its validated guest reads and settled menu owner.
void MinorityPreferencesSync(X86Context& ctx,uint8_t* base,uint32_t ui) {
    pc::NativeMenuState s;s.owner=ui;
    uint32_t manager=0,input=0,world=0,hero=0,outer=0,cheats=0;
    constexpr uint32_t offsets[]={0x5a4,0x597,0x595,0x596,0x598};
    if(!Read(base,0x2dbd0c,s.profile)||!s.profile||s.profile>UINT32_MAX-0x1924 ||
       !Read(base,0x2df858,manager)||!Read(base,manager,outer)||
       !Field(base,s.profile,0x59c,s.angle)||s.angle<0||s.angle>3||
       !Read(base,0x2dc084,input)||!input)return;
    for(unsigned i=0;i<5;++i)if(!Field(base,s.profile,offsets[i],s.options[i])||s.options[i]>1)return;
    s.gameplay=outer==3&&Read(base,0x2dafe8,world)&&Field(base,world,0x110,hero)&&hero;
    if(!Read(base,0x2e0dec,cheats)||!Field(base,cheats,8,s.cheats))cheats=0;
    s.gameplay=s.gameplay&&cheats!=0;
    std::array<uint8_t,31> saved_cheats{},earned_cheats{};
    if(!Field(base,s.profile,0x18e5,saved_cheats)||!Field(base,s.profile,0x1904,earned_cheats))return;
    if(!s.gameplay) {
        s.cheats=0;
        for(unsigned i=0;i<31;++i)if(saved_cheats[i])s.cheats|=1u<<i;
    }
    std::array<uint8_t,8192> stack{};
    if(ctx.esp<stack.size()||!Read(base,ctx.esp-stack.size(),stack))return;
    pc::NativeMenuCommand command;
    if(!pc::NativeMenuExchange(s,command))return;
    auto invoke=[&](uint32_t target,uint32_t receiver,std::initializer_list<uint32_t> args) {
        auto c=ctx;c.ecx=receiver;
        for(auto a=args.end();a!=args.begin();) {c.esp-=4;const uint32_t v=*--a;std::memcpy(base+c.esp,&v,4);}
        c.esp-=4;constexpr uint32_t ret=0xfffffff0;std::memcpy(base+c.esp,&ret,4);
        x86_icall(c,base,target);return c.eax;
    };
    auto put=[&](uint32_t a,auto value){std::memcpy(base+a,&value,sizeof(value));};
    bool ok=false;
    if(command.kind==1 && command.index<5 && command.value<2) {
        const auto index=command.index;const bool enabled=command.value!=0;
        uint32_t object=0,flags=0;
        if(index==0 && Read(base,0x2ef97c,object)&&Read(base,object,flags)) {
            put(object,enabled?flags&~1u:flags|1u);ok=true;
        } else if(index==1 && Read(base,0x2e0cec,object)&&Field(base,object,0x1c,flags)) {
            put(object+0x1c,enabled?flags&~2u:flags|2u);ok=true;
        } else if(index==2)ok=true;
        else if(index==3 && Read(base,0x2dbd1c,object) && (!object||Field(base,object,0x2cc,flags))) {
            if(object)invoke(0x27970,object,{command.value});ok=true;
        } else if(index==4 && Field(base,input,0x108,flags)) {
            invoke(0x50700,input,{6,command.value});ok=true;
        }
        if(ok)put(s.profile+offsets[index],uint8_t(command.value));
    } else if(command.kind==2 && command.value<4) {
        uint32_t camera=0;float angle=0,old=0;
        if(Read(base,0x2dbd1c,camera)&&Read(base,0x286430+4*command.value,angle)&&
           (!camera||Field(base,camera,0x3b0,old))) {
            put(s.profile+0x59c,command.value);if(camera)put(camera+0x3b0,angle);ok=true;
        }
    }

    if(command.kind==4 && command.index<31 && command.index!=3 && command.value<2) {
        uint32_t type=0;const auto id=command.index;
        if(Read(base,0x2aceb8+4*id,type)&&type<=3) {
            const bool enabled=(s.cheats&(1u<<id))!=0;
            if(!s.gameplay && (type==2||type==3))ok=true;
            else if(s.gameplay && type==2 && enabled==(command.value!=0))ok=true;
            else if(s.gameplay) {
                const auto result=invoke(0xb6060,cheats,{id});
                uint32_t active=0;
                ok=type==3 ? Field(base,cheats,8,active)&&(active&(1u<<id)) : result<=5&&result!=4;
            }
            if(ok && (type==2||type==3)) {
                put(s.profile+0x1904+id,uint8_t(1));
                put(s.profile+0x18e5+id,uint8_t(type==3?1:command.value));
            }
        }
    }
    std::memcpy(base+ctx.esp-stack.size(),stack.data(),stack.size());
    pc::NativeMenuResult(ok);
}
