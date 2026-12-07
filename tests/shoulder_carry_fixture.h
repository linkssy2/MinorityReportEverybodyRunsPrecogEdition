// Shared private fixture state for the native turn and authored-root tests.
constexpr uint32_t carry_registry=0x100000, carry_target=0x110000, carry_body=0x112000,
    carry_state=0x113000, carry_name=0x116000;
void CarryPair(uint32_t active_tree,uint32_t root_node,uint32_t clip=0x9800) {
    W(0x2db9f8,carry_registry);W(carry_registry+0xa0,hero);W(carry_registry+0xa4,8u);
    W(carry_registry+0xa8,carry_target);W(carry_registry+0xac,8u);
    W(hero+0x134,0x10001u);W(hero+0x10,1u);W(hero+0x108,int16_t(-1));
    W(body+0x30,0x12u);W(body+0x7c,state);W(state,0x28cfb8u);W(state+4,0x12u);
    W(state+8,3u);W(state+0xc,0x10009u);W(state+0x20,MoveVector{0,0,-1});W(state+0x34,0u);W(state+0x6c,2u);
    W(carry_target+0x134,0x10009u);W(carry_target+0x130,carry_body);W(carry_target+0x154,-20.f);
    W(carry_body+0x30,0x13u);W(carry_body+0x80,carry_state);W(carry_state,0x28d018u);
    W(carry_state+4,0x13u);W(carry_state+0xc,1u);W(carry_state+0x10,0x10001u);
    W(hero+0xa0,0x9000u);W(0x9000,active_tree);W(active_tree+8,hero);W(active_tree+4,uint16_t(0x1010));
    W(active_tree+0x44,carry_name);W(active_tree+0x48,clip);W(active_tree+0x58,1.f);
    W(active_tree+0x74,0x9100u);W(active_tree+0x78,0x9104u);W(0x9100,root_node);W(root_node+8,hero);
    constexpr char name[]="JB_grab_move_forward";std::memcpy(guest.data()+carry_name+4,name,sizeof(name));
}
