#pragma once

#include "BUI_kit.h"

namespace bui_pie {

class PieWindow;

void register_pointer_window(BKContext* ctx, PieWindow* window);
void unregister_pointer_window(BKContext* ctx);
PieWindow* find_pointer_window(BKContext* ctx);

}
