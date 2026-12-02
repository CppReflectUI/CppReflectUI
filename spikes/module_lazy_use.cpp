#include <cstdio>
#include <meta>
import crui;
int main() { auto l = crui::make_label(); crui::label_set<"text">(l, "from module"); std::printf("%s\n", crui::text(l)); }
