#pragma once
#include <Arduino.h>

struct BindingInfo {
    bool          bound    = false;
    String        pc_id;
    String        pc_name;
    unsigned long bound_at = 0;
};

class BindingManager {
public:
    static bool load(BindingInfo& info);
    static bool save(const BindingInfo& info);
    static void clear();
};
