// Included after the shared runtime declarations and native battle adapter.
static bool unified_coop_signatures(){
 struct Signature {uintptr_t rva;unsigned length;unsigned char bytes[16];};
 const Signature signatures[]={
  {0xe4b0a0,10,{0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20}},
  {0xc94e50,14,{0x48,0x83,0xec,0x48,0x48,0x8b,0x05,0xa5,0x15,0x1d,0x01,0x4c,0x8b,0xd1}},
  {0x10f2390,15,{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18}},
  {0x97f250,8,{0x0f,0xb6,0x81,0xc2,0x07,0,0,0xc3}},
  {0x9ae1a0,8,{0x48,0x8b,0xc4,0x57,0x41,0x54,0x41,0x55}},
  {0x974ca0,10,{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10}},
  {0x98a79e,8,{0xe8,0xfd,0xa4,0xfe,0xff,0x48,0x85,0xc0}},
  {0x982800,8,{0x48,0x83,0xec,0x28,0xe8,0x07,0xba,0x0a}},
  {0x9a2920,9,{0x40,0x55,0x57,0x41,0x56,0x48,0x83,0xec,0x40}},
  {0xe60aa0,14,{0x4c,0x8b,0xdc,0x55,0x57,0x41,0x56,0x49,0x8d,0xab,0xe8,0xfe,0xff,0xff}},
  {0x10780a0,13,{0x48,0x83,0xec,0x28,0x48,0x85,0xc9,0x0f,0x84,0x92,0,0,0}},
 };
 for(const auto& s:signatures)if(memcmp((void*)(base+s.rva),s.bytes,s.length)){event("unified_coop_signature_rejected",s.rva);return false;}
 return true;
}
static void unified_mode_tick(bool online){
 static bool was_online=false;
 if(online==was_online)return;was_online=online;menu_suspended_visit=false;
 // The mode boundary is on the owning game thread. Do not carry solo records,
 // pending confirmations or companions into an expedition.
 release_lightning();restore(owner()+0x3470);restore_boss_name();
 if(online)session_mark(false); // Do not resume a departed solo arena after a network disconnect.
 record_enter(false);if(label_state)InterlockedExchange(&label_state->records_visible,0);entry_active=false;pending_travel_confirm=0;requested_travel_item=0;
 companion_invited=companion_forcing=false;settings_active=settings_pending=false;
 armed=false;phase=sets=0;needs_refresh=true;reset_observation();
 boss_aliases={};memset(last_written,0,sizeof last_written);selected_floor=0;revenge_pending=0;player_was_dead=false;
 session_mode=endless::SessionMode::Native;
 session_restored=false;event("unified_mode_changed",online);
 if(!online){
  coop_public_bound=0;coop_public_hello_sent=0;coop_public_hello_received=0;coop_public_hello_mismatches=0;
  if(coop_battle){coop_battle->fail("coop_returned_offline");coop_battle.reset();}
  coop_public_ready=0;coop_public_halted=0;coop_public_members=0;coop_public_host=0;coop_public_phase=0;coop_public_round=0;coop_public_batch=0;coop_public_kills=0;coop_public_world=0;coop_public_floor=0;coop_halted=false;coop_native=CoopNativeAdapter{};
  if(coop_display)coop_display->visible=0;
  coop_bound_room={};coop_lobby=0;coop_peers.clear();coop_roster.clear();coop_party_at=0;
 }
}
