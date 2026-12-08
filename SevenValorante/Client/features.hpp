#pragma once
#include "memory.hpp"

class FeatureManager {
    Memory* mem;
public:
    FeatureManager(Memory* m);
    void RunAimbot();
    void RunESP();
    void RunTrigger();
};
