#include "oblivion_plugin_order.h"
#include <assert.h>

int main(void) {
    const char *game = "/storage/Game/";
    assert(oblivion_plugin_time(game, "Data/One.esp", 42) == 42);
    oblivion_order_add("Oblivion.esm");
    oblivion_order_add("Two.esp");
    oblivion_order_add("One.ESP");
    oblivion_order_add("Mod.bsa");
    oblivion_order_add("../outside.esp");
    time_t base = oblivion_plugin_time(game, "/storage/Game/data/Oblivion.esm", 500);
    time_t two = oblivion_plugin_time(game, "Data/Two.ESP", 40);
    time_t one = oblivion_plugin_time(game, "./Data/one.esp", 10);
    assert(base > 500 && base < two && two < one);
    assert(oblivion_plugin_time(game, "/storage/Game/Data//One.esp", 42) == one);
    assert(oblivion_plugin_time(game, "/storage/Game2/Data/One.esp", 42) == 42);
    assert(oblivion_plugin_time(game, "Data/other/One.esp", 42) == 42);
    assert(oblivion_plugin_time(game, "Data/Mod.bsa", 42) == 42);
    assert(oblivion_plugin_time(game, "Data/Unknown.esp", 42) == 42);
    assert(oblivion_plugin_time(game, "Saves/One.esp", 42) == 42);
    oblivion_order_reset();
    assert(oblivion_plugin_time(game, "Data/One.esp", 42) == 42);
}
