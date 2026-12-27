#pragma once
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "pluginterfaces/gui/iplugview.h"
Steinberg::IPlugView* createEditor(Steinberg::Vst::SingleComponentEffect* effect);
