// Independent ownership/partition cases; the parent fixture executes original E7630.
namespace lifetime_cases {
using weapon_magazine::Owner;
Owner Current(){Owner o;CHECK(weapon_magazine::Current(base,weapon,component,o));return o;}
void Equip(const Owner& o){W(R<uint32_t>(controller+0x14)+0xc,o.handle);}
weapon_magazine::Magazine* Find(const Owner& o){
    Equip(o);Owner current;CHECK(weapon_magazine::Current(base,o.weapon,o.component,current));return weapon_magazine::Find(current,true);
}
void Delta(uint32_t caller,int delta){
    X86Context c{};c.ecx=component;c.esp=0x300000;c.fcw=0x27f;W(c.esp,caller);W(c.esp+4,delta);
    sub_000E7630(c,base);CHECK(c.esp==0x300008&&c.top==0);
}
void Invariant(const Owner& o){
    auto* m=Find(o);CHECK(m);const int total=R<int>(o.component+0x1c);CHECK(m->loaded>=0&&m->loaded<=total&&m->loaded<=m->capacity);
    int loaded=-1,reserve=-1;CHECK(MinorityWeaponAmmoDisplay(base,o.weapon,o.component,100,loaded,reserve));CHECK(loaded+reserve==total&&reserve>=0);
}
Owner Additional(unsigned i){
    auto o=Current();const uint32_t w=0x80000+i*0x1000,c=w+0x400,h=0x2000+((32+i)<<3);
    std::memcpy(base+w,base+weapon,0x200);std::memcpy(base+c,base+component,0x30);
    W(w+0x134,h);W(w+0x13c,c);W(c+4,w);W(c+0x1c,10);W(c+0x20,10);
    W(registry+0xa0+((h>>3)&0x3ff)*8,w);W(registry+0xa4+((h>>3)&0x3ff)*8,h>>13);
    o.weapon=w;o.component=c;o.handle=h;return o;
}
void Invalidate(const Owner& o){
    X86Context c{};c.ecx=o.component;const auto before=c;const auto bytes=guest;
    MinorityWeaponMagazineDestroyed(c,base);CHECK(!std::memcmp(&c,&before,sizeof(c))&&guest==bytes);
}
void Run(){
    Setup();Frame();auto o=Current();auto* m=Find(o);CHECK(m&&m->loaded==5&&m->capacity==5);
    Delta(0xe7a76,-2);CHECK(m->loaded==3);Invariant(o);
    Delta(0xe7b04,2);CHECK(m->loaded==3&&R<int>(component+0x1c)==10);Invariant(o);
    enabled=false;Owner rejected;CHECK(!weapon_magazine::Current(base,weapon,component,rejected));Delta(0xe7a76,-1);CHECK(m->loaded==2);
    enabled=true;CHECK(Find(o)==m&&m->loaded==2);Invariant(o);
    auto other=Additional(1);Find(other)->loaded=1;CHECK(Find(o)->loaded==2);CHECK(Find(other)->loaded==1);Equip(o);
    const auto flow=R<uint32_t>(0x2df858),child=R<uint32_t>(flow+0x10);W(child+0xc,5u);
    CHECK(!weapon_magazine::Current(base,weapon,component,rejected));W(child+0xc,3u);CHECK(Find(o)->loaded==2);
    Delta(0x37e29,-2);CHECK(!weapon_magazine::Find(o,false));CHECK(Find(o)->loaded==5&&R<int>(component+0x1c)==7);CHECK(Find(other)->loaded==1);Invariant(o);
    Find(o)->loaded=4;W(aprops+0xe8,3);CHECK(Find(o)->capacity==3&&Find(o)->loaded==3);
    W(aprops+0xe8,1);CHECK(Find(o)->capacity==5&&Find(o)->loaded==3);Invariant(o);
    W(component+0x1c,20);CHECK(Find(o)->capacity==5&&Find(o)->loaded==3);int total,cap,cost;
    CHECK(weapon_magazine::Numbers(o,action,total,cap,cost)&&total==20&&cap==5);
    std::puts("PASS lifetime: native shot/pickup/save/off-mode arithmetic, equip/pause retention and alternate-cost partition conservation.");

    Setup();Frame();o=Current();m=Find(o);m->loaded=2;Invalidate(o);CHECK(!weapon_magazine::Find(o,false));CHECK(Find(o)->loaded==5);
    m=Find(o);m->loaded=1;const auto old=o;W(weapon+0x134,o.handle+0x2000);W(registry+0xa4+((o.handle>>3)&0x3ff)*8,(o.handle+0x2000)>>13);
    W(R<uint32_t>(controller+0x14)+0xc,o.handle+0x2000);CHECK(!weapon_magazine::Alive(*m));o=Current();CHECK(o.handle!=old.handle&&Find(o)->loaded==5);
    W(component+0x18,o.hero_handle+0x2000);CHECK(!weapon_magazine::Current(base,weapon,component,rejected));W(component+0x18,o.hero_handle);
    m=Find(o);W(component,0x285b00u);CHECK(!weapon_magazine::Alive(*m));CHECK(!weapon_magazine::Current(base,weapon,component,rejected));
    std::puts("PASS lifetime: constructor-address invalidation, handle-generation reuse, owner mismatch and retired component rejection.");

    Setup();Frame();o=Current();std::array<Owner,33> owners{};owners[0]=o;Find(o)->loaded=0;
    for(unsigned i=1;i<33;++i){Equip(o);owners[i]=Additional(i);if(i<32)Find(owners[i])->loaded=int(i%5);}
    const auto records=weapon_magazine::magazines;CHECK(!Find(owners[32]));CHECK(!std::memcmp(records.data(),weapon_magazine::magazines.data(),sizeof(records)));
    W(owners[7].component,0x285b00u);auto* replacement=Find(owners[32]);CHECK(replacement&&replacement->loaded==5);
    for(unsigned i=0;i<32;++i)if(i!=7)CHECK(Find(owners[i])->loaded==int(i%5));
    std::puts("PASS lifetime:32 live records saturate without eviction; only invalid identity is reclaimed, all other counts retained.");

    Setup();Frame();o=Current();m=Find(o);m->loaded=2;using weapon_magazine::Stage;
    weapon_magazine::reload={o,Stage::Playing,1,2,3};
    X86Context c{};c.esi=weapon;c.edi=component;c.ebx=proc;c.esp=0x300000;
    W(c.esp+0x1c,hero+0x100);W(c.esp+0x14,controller+0x100);MinorityWeaponMagazineFrame(c,base);
    CHECK(weapon_magazine::reload.stage==Stage::Playing&&m->loaded==2);
    W(body+0x140,proc+0x1000);W(proc+0x1004,hero);c.ebx=proc+0x1000;W(c.esp+0x1c,hero);W(c.esp+0x14,controller);
    MinorityWeaponMagazineFrame(c,base);CHECK(weapon_magazine::reload.stage==Stage::None&&m->loaded==2);
    W(body+0x140,proc);weapon_magazine::reload={o,Stage::Playing,1,2,3};enabled=false;c.ebx=proc;MinorityWeaponMagazineFrame(c,base);enabled=true;
    CHECK(weapon_magazine::reload.stage==Stage::None&&Find(o)->loaded==2);
    weapon_magazine::reload={o,Stage::Playing,1,2,3};Invalidate(o);CHECK(weapon_magazine::reload.stage==Stage::None);
    std::puts("PASS lifetime: NPC callback retains reload; procedure/off-mode/destruction cancels authority without refill.");

    Setup();Frame();o=Current();m=Find(o);Delta(0xe7a76,-3);CHECK(m->loaded==2&&m->initialized);
    const uint32_t database=R<uint32_t>(body+0xf4);W(body+0xf4,0x60000u);
    CHECK(!weapon_magazine::Find(o,true)&&m->loaded==2&&m->initialized&&!m->supported);
    Delta(0xe7a76,-1);CHECK(m->loaded==1&&R<int>(component+0x1c)==6);
    W(body+0xf4,database);CHECK(Find(o)==m&&m->loaded==1&&m->initialized&&m->supported);Invariant(o);
    std::memcpy(base+0x70000,base+body,0x200);W(hero+0x130,0x70000u);o=Current();
    CHECK(Find(o)==m&&m->loaded==1&&m->owner.body==0x70000);Invariant(o);
    std::puts("PASS lifetime: supported/PAS-missing/native-shot/support-restored and body replacement retain loaded count without reseeding.");

    Setup();Frame();o=Current();m=Find(o);m->loaded=0;CHECK(weapon_magazine::Unavailable(o,action));
    W(0x2e0dec,0x60000u);W(0x60008,0x20u);W(0x2dbc08,0u);CHECK(!weapon_magazine::Unavailable(o,action));
    W(0x2dbc08,0x61000u);W(0x6106c,1u);CHECK(weapon_magazine::Unavailable(o,action));
    W(action+0x1c,4u);CHECK(!weapon_magazine::Unavailable(o,action));
    std::puts("PASS lifetime: empty-magazine infinite-ammo exemption, native game-mode exception and no-ammo action flag.");
}
}
void LifetimeCases(){lifetime_cases::Run();}
