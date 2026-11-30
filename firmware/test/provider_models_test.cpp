#include "ProviderModels.h"
#include <cassert>
#include <cstdio>
int main(){
 assert(providers::timestamp("2024-01-01T00:00:00Z")==1704067200);
 assert(providers::timestamp("2024-01-01T01:30:00.123456789+01:30")==1704067200);
 assert(providers::timestamp("2023-12-31T19:00:00-05:00")==1704067200);
 assert(providers::timestamp("2024-02-30T00:00:00Z")==-1);
 assert(providers::timestamp("2024-01-01T00:00:00")==-1);
 puts("provider timestamp tests passed");
}
