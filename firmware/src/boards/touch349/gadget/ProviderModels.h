#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>
#include <functional>
#include "IntegrationConfig.h"
namespace providers {
constexpr size_t BODY_LIMIT=49152;
int64_t timestamp(const char *value);
enum class Service : uint8_t { Spotify, Stocks };
enum class Action : uint8_t { Poll, Play, Pause, Next, Previous, Playlists, Playlist, Devices };
struct Job {Service service=Service::Spotify; Action action=Action::Poll; uint32_t generation=0, revision=0; char target[128]={}; char device[80]={};};
struct Request {std::string host,path,method="GET",body; std::vector<std::pair<std::string,std::string>> headers; std::function<bool()> permitted;};
struct Response {int code=-1; std::string body; unsigned retryAfter=0;};
struct Quote {char symbol[12]={}; double price=0, change=0; int64_t time=0; bool valid=false,hasChange=false;};
struct Entry {char name[64]={},id[128]={}; bool active=false;};
struct Snapshot {
 Service service=Service::Spotify; uint32_t generation=0,revision=0; bool ready=false,playing=false,noDevice=false;
 char status[96]={},title[96]={},artist[96]={},device[80]={};
 Quote quotes[8]; Entry entries[8]; uint8_t count=0; unsigned retryAfter=0;
};
class Transport {public: virtual ~Transport()=default; virtual Response send(const Request&)=0;};
class Environment {public: virtual ~Environment()=default;
 virtual uint64_t monotonicMs()=0; virtual int64_t epoch()=0;
 virtual bool spotify(integrations::SpotifyConfig&)=0; virtual bool stocks(integrations::StockConfig&)=0;
 virtual bool current(const Job&)=0; virtual bool rotate(const char*,uint32_t)=0;
};
class Engine {
 Transport &transport; Environment &env;
 std::string access; uint64_t expires=0; uint32_t tokenRevision=0;
 Snapshot lastStocks; uint32_t stocksRevision=0;
 uint64_t spotifyRetry=0,stocksRetry=0;
 bool refresh(Job&,Snapshot&); Response request(Job&,Request&,Snapshot&);
public: Engine(Transport&t,Environment&e):transport(t),env(e){}
 bool execute(Job job,Snapshot &out);
};
}
