// A sidecar marks only explicitly chosen infinite missions, per character slot.
// Native save files are never edited and regular 26-30 entry clears the marker.
static std::atomic<bool> session_restored{false};
static void session_mark(bool selected){
 int slot=active_save_slot();if(slot<0)return;
 wchar_t path[32768],key[40];swprintf(path,32768,L"%ls\\Sessions.ini",directory);swprintf(key,40,L"SAVEDATA%02d",slot);
 if(!WritePrivateProfileStringW(L"Infinite",key,selected?(session_mode==endless::SessionMode::Expedition?L"2":L"1"):L"0",path))event("session_marker_write_failed",slot,GetLastError());
 session_restored=true;
}
static void session_resume(){
 if(!framework_enabled||session_restored||entry_active||stop_requested)return;
 auto o=owner();if(!o||get<int>(o+0x1d40)!=0||get<int>(o+0x21b4)<134||get<int>(o+0x21b4)>138)return;
 auto world=get<int>(o+0x21b8);if(world!=1&&world!=3&&world!=4)return;
 int slot=active_save_slot();if(slot<0)return;
 wchar_t path[32768],key[40];swprintf(path,32768,L"%ls\\Sessions.ini",directory);swprintf(key,40,L"SAVEDATA%02d",slot);
 session_restored=true;
 auto mode=GetPrivateProfileIntW(L"Infinite",key,0,path);if(mode!=1&&mode!=2)return;
 if(world==4&&mode!=2)return;
 session_mode=static_cast<endless::SessionMode>(mode);
 if(!endless::native_floor_valid(session_mode,get<int>(o+0x21b4)))return;
 entry_active=true;if(!load_pool_settings()){entry_active=false;return;}
 needs_refresh=true;record_enter(infinite_mode());event("saved_extended_session_resumed",slot,mode,world);
}
