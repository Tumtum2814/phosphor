#pragma once
#include "ProviderModels.h"
// UI-thread API. One serialized TLS worker is shared by both applications.
void NetworkApps_Begin();
void NetworkApps_Enter(providers::Service);
void NetworkApps_Exit(providers::Service);
bool NetworkApps_Submit(providers::Service,providers::Action,const char *target="",const char *device="");
bool NetworkApps_Read(providers::Service,providers::Snapshot &);
bool NetworkApps_Busy(providers::Service);
int64_t NetworkApps_Epoch();
#ifdef PROVIDER_HOST_TEST
void NetworkApps_TestTransport(providers::Transport *);
void NetworkApps_TestStep();
void NetworkApps_TestEpoch(int64_t);
void NetworkApps_TestSeed(providers::Service,const providers::Snapshot &); // render fixtures only
#endif
