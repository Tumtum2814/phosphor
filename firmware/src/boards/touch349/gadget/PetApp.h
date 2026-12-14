#pragma once
#ifdef PET_HOST_TEST
#include <PetHost.h>
#else
#include "Apps.h"
#endif
#include "PetModel.h"

extern const App APP_POKEMON;
void PetApp_Begin();
#ifdef PET_HOST_TEST
struct DateTime;
namespace pet_host {
void setRtc(const DateTime &);
pet::World &world();
int view();
int x();
int snack();
bool missing();
bool saveError();
uint32_t moveRemaining();
void reset();
void forcePose(uint8_t action,uint32_t time_ms=UINT32_MAX,int at_x=310);
}
#endif
