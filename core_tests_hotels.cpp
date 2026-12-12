#include <iostream>
#include "BookingSystem.h"
#include "HotelSystem.h"
#include "Itinerary.h"
int main(){
  FlightNetwork net; Date today(2026,12,8); BookingSystem sys(net,today); HotelSystem hs(net,today);
  int fails=0; auto chk=[&](bool c,const char* m){ std::cout<<(c?"[PASS] ":"[FAIL] ")<<m<<"\n"; if(!c)++fails; };
  chk(hs.hotelCount()==net.airportCount()*6,"6 hotels for every airport");
  bool allHave=true; for(int a=0;a<net.airportCount();++a) if(hs.hotelsNear(a,HotelSort::Nearest).size()!=6) allHave=false;
  chk(allHave,"every airport has hotels near it");
  auto n=hs.hotelsNear(net.airportIndex("CAI"),HotelSort::Nearest);
  chk(hs.hotel(n[0]).distanceKm<=hs.hotel(n[1]).distanceKm,"sorted by distance");
  auto c=hs.hotelsNear(net.airportIndex("CAI"),HotelSort::Cheapest);
  chk(hs.hotel(c[0]).rooms[0].price<=hs.hotel(c[5]).rooms[0].price,"sorted by price");
  for(int i:n){const Hotel&h=hs.hotel(i); std::cout<<"   "<<h.name<<" "<<h.stars<<"* "<<h.distanceKm<<"km rating "<<h.rating<<" std $"<<h.rooms[0].price<<"\n";}
  std::string err; Date in=today.addDays(5);
  chk(hs.book(n[0],0,1,"Mona Ali",2,0,Date(2025,1,1),2,err)==nullptr,"past check-in rejected");
  chk(hs.book(n[0],0,1,"",1,0,in,2,err)==nullptr,"empty guest rejected");
  chk(hs.book(n[0],0,1,"Mona",3,0,in,2,err)==nullptr,"too many guests for 1 standard room");
  int left=hs.roomsLeft(n[0],0,in,2);
  HotelBooking* b=hs.book(n[0],0,1,"Mona Ali",2,0,in,2,err);
  chk(b&&hs.roomsLeft(n[0],0,in,2)==left-1,"booking takes one room");
  chk(b&&hs.findByCode(b->code)==b,"hotel booking found by code");
  chk(hs.cancel(b->code,err)&&hs.roomsLeft(n[0],0,in,2)==left,"cancel gives the room back");
  chk(!hs.cancel(b->code,err),"cancel twice fails");
  // sell out
  int l2=hs.roomsLeft(n[0],2,in,1); int booked=0;
  while(hs.roomsLeft(n[0],2,in,1)>0){ int r=std::min(MAX_ROOMS,hs.roomsLeft(n[0],2,in,1)); if(!hs.book(n[0],2,r,"Sold Out",r,0,in,1,err)) break; booked+=r; }
  chk(booked==l2 && hs.book(n[0],2,1,"X Y",1,0,in,1,err)==nullptr,"sold-out rooms rejected");
  // transit example India -> Egypt
  auto r=net.findRoutes(net.airportIndex("DEL"),net.airportIndex("CAI"),Priority::Fastest);
  for(auto&o:r){ std::string s; for(auto&x:net.routeCodes(o)) s+=x+" "; std::cout<<"   DEL->CAI: "<<s<<" stops "<<o.stops<<"\n"; }
  chk(!r.empty()&&r[0].stops>=1,"India -> Egypt goes through a transit airport");
  auto lt=legTimes(net,r[0]); chk(lt.size()==r[0].flights.size()&&lt[0].transitAfter==LAYOVER_MIN,"leg times with transit");
  std::vector<Passenger> kid={{"Adult One",false,0},{"Kid One",true,1}};
  chk(sys.book(r[0],today.addDays(3),kid,{0,1},false,err)==nullptr,"child age 1 rejected");
  std::cout<<"fails="<<fails<<"\n"; return fails;}
