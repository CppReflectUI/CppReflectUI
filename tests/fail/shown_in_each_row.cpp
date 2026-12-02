#include <crui/list.hpp>
#include <crui/crui.hpp>
#include <crui/shown.hpp>
struct track {
  int id;
};
constinit crui::list<track, 4> tracks;
enum class look { small, large };
constinit crui::state<look> size{look::small};
constexpr auto a = crui::label();
constexpr auto ui = crui::column()[crui::each(tracks, &track::id)[crui::group()[crui::shown(size)[crui::is<look::small>(a), crui::otherwise()]]]];
void f(crui::obj parent) { auto root = crui::mount<ui>(parent); }
