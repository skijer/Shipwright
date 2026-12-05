#pragma once

#include <cstddef>
#include <vector>
#include "soh/Enhancements/randomizer/randomizerEnums.h"

class ItemLocation;

void AddItemToPool(RandomizerGet item, int plentifulCount, size_t balancedCount, size_t scarceCount = 1,
                   size_t minimalCount = 1, bool iceTrapModel = true);
RandomizerGet GetJunkItem();
void GenerateItemPool();

extern std::vector<RandomizerGet> itemPool;
