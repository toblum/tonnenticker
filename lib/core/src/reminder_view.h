#pragma once

#include <lvgl.h>

#include "agenda.h"
#include "texts.h"

namespace tonnenticker {

// Shows what to put out now, as large as possible and in an orange evening light, so nobody
// mistakes it for the everyday view. The collections after it shrink to one line.
void build_reminder(lv_obj_t* parent, const Agenda& agenda, Day today, const Texts& text);

}  // namespace tonnenticker
