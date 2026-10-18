#pragma once
#include <string>
#include <vector>

#include "simulation.h"

// --------- NAMED BALANCE PARAMETERS --------- //
// The knobs a headless run can override (`--set name=value`) and the tuner sweeps.
// Adding a knob = one line in params.cpp.
bool set_param(Simulation& sim, const std::string& name, float value);   // false: unknown name
bool get_param(const Simulation& sim, const std::string& name, float& value);
std::vector<std::string> param_names();
