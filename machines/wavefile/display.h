#pragma once
#include <opxy/sample_display.hpp>
#include "frame.h"

// Wavestack's flipbook frame and state (frame.h), for Wavefile's screen.
namespace wavefile {
using Frame = wavestack::Frame;
using DisplayState = wavestack::DisplayState;
}
