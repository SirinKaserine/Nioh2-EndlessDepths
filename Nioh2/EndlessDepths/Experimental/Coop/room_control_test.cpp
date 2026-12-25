#include "room_control.hpp"
#include "protocol.hpp"
#include <cstdio>
#include <cstdlib>
using namespace endless::coop;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
int main(){
 auto room=room_view(100,1,2,{2,1});CHECK(room.known);CHECK(room.roster==std::vector<uint64_t>({1,2}));
 for(auto ids:std::vector<std::vector<uint64_t>>{{},{1,1},{0,1},{1,3},{2,3},{1,2,3,4}})
  CHECK(!room_view(100,1,2,ids).known);
 CHECK(!room_view(100,0,2,{1,2}).known);CHECK(!room_view(100,1,0,{1,2}).known);
 CHECK(room_action({},room,true,false)==RoomAction::Keep);
 CHECK(room_action(room,room,true,false)==RoomAction::Keep);
 CHECK(room_action(room,{},false,false)==RoomAction::Keep); // Never attach mid-mission.
 CHECK(room_action(room,{},false,true)==RoomAction::Bind);
 CHECK(room_action(room,room,true,true)==RoomAction::Keep);
 auto single=room_view(100,1,1,{1});CHECK(room_action(single,room,true,true)==RoomAction::Clear);
 CHECK(room_action(single,room,true,false)==RoomAction::Halt);
 for(auto changed:{room_view(100,2,1,{1,2}),room_view(200,1,2,{1,2}),room_view(100,1,2,{1,2,3})}){
  CHECK(room_action(changed,room,true,false)==RoomAction::Halt);
  CHECK(room_action(changed,room,true,true)==RoomAction::Bind);
 }
 CHECK(room_action(room_view(0,1,2,{1,2}),room,true,false)==RoomAction::Keep);
 VisitBoundary visit;CHECK(!visit.update(true,0));CHECK(!visit.update(true,1));
 CHECK(!visit.update(false,2));CHECK(!visit.update(true,3));CHECK(!visit.update(true,3)); // Retry upstairs is still world 3.
 CHECK(!visit.update(false,4));CHECK(visit.update(false,0));CHECK(!visit.update(false,0));
 CHECK(!visit.update(false,3));CHECK(!visit.update(false,0)); // Ordinary mission is not our visit.
 CHECK(!visit.update(true,3));CHECK(visit.update(true,0));
 // Old controls cannot bind a new visit. A stale unconfirmed Hello must not
 // poison the new handshake when players reach the lobby at different times.
 std::array<uint8_t,32> digest{};
 Session old_host(true,100,digest),old_guest(false,200,digest);
 auto stale_hello=old_host.packet(Kind::Hello);
 old_guest.receive(stale_hello);old_host.receive(old_guest.packet(Kind::Hello));old_guest.receive(old_host.packet(Kind::Hello));
 auto old_control=old_host.packet(Kind::Activate);
 Session host(true,300,digest),guest(false,400,digest);
 CHECK(guest.receive(old_control)==Result::Rejected);
 CHECK(guest.receive(stale_hello)==Result::Accepted);CHECK(!guest.ready);
 CHECK(guest.receive(host.packet(Kind::Hello))==Result::Accepted);CHECK(!guest.ready);
 CHECK(host.receive(guest.packet(Kind::Hello))==Result::Accepted);CHECK(host.ready);
 CHECK(guest.receive(host.packet(Kind::Hello))==Result::Accepted);CHECK(guest.ready);
 CHECK(guest.receive(old_control)==Result::Rejected);
 CHECK(guest.receive(stale_hello)==Result::Rejected);
 Session fresh(false,500,digest);auto ongoing=old_host.packet(Kind::Hello);ongoing.round=2;ongoing.guest_nonce=0;
 CHECK(fresh.receive(ongoing)==Result::Rejected);CHECK(fresh.peer_nonce==0);
 std::printf("{\"checks\":%u,\"status\":\"passed\",\"scope\":\"room lifecycle and fresh-visit isolation\"}\n",checks);
}
