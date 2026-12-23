// The music of the board's card on the watch's player page.

#pragma once

#include <crui/task.hpp>

// Tells the page what plays and hands the wearer's wishes to the player. Spawn it once, after the card and
// the speaker have started; it belongs to the whole program. When there is no music the page says so.
crui::task<> follow_the_music(bool speaker, bool card);
