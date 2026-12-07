// Shared native firearm ownership setup for the existing contact/movement fixtures.
constexpr uint32_t contact_weapon=0xb1000,contact_weapon_component=0xb2000,
    contact_weapon_props=0xb3000,contact_hero_body=0xb4000,contact_other_body=0xb5000,
    contact_other_props=0xb6000;
void ArmedContactSetup(uint32_t player,uint32_t target,uint32_t tag=0x50435246,bool robot=true) {
    const auto control=R(player+0x13c),registry=R(0x2db9f8);
    W(control+4,0x021f0060u);W(control+0x118,contact_weapon);
    W(player+0x130,contact_hero_body);W(contact_hero_body+0x30,0u);
    constexpr uint32_t handle=0x801au;
    W(contact_weapon+0x134,handle);W(registry+0xa0+3*8,contact_weapon);W(registry+0xa4+3*8,4u);
    W(contact_weapon+0x13c,contact_weapon_component);W(contact_weapon_component,0x28c560u);
    W(contact_weapon_component+4,contact_weapon);W(contact_weapon_component+0x18,R(player+0x134));
    W(contact_weapon+0x140,contact_weapon_props);W(contact_weapon_props+8,tag);
    W(target+0x130,contact_other_body);W(contact_other_body+0x30,robot?1u:8u);
    W(target+0x140,contact_other_props);W(contact_other_props+8,robot?0x424f5431u:0x54485547u);
    W(contact_other_props+0x28,robot?2u:0u);W(target+0x144,0x04000000u);
}
