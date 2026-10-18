#pragma once
#include "nes/mmc.h"
extern mapintf_t map0_intf;
extern mapintf_t map1_intf;
extern mapintf_t map2_intf;
extern mapintf_t map3_intf;
extern mapintf_t map4_intf;
extern mapintf_t map7_intf;
static const mapintf_t *mappers[] = {&map0_intf, &map1_intf, &map2_intf, &map3_intf, &map4_intf, &map7_intf, NULL};
