// vk_pages.h - the cars that come with the studio, each drawn as one design in a page of text (vk_drawing.h): body lines,
// grille, bumpers, headlamps and tail lamps that belong together. A recipe names its page by number (P_PAGE), so a saved car
// stays as small as before. A page may hold alternatives for a part; which one a car wears is the part's own number:
// 255 the page's first grille (lamp, bumper, tail lamp), 254 the second and so on. Any smaller number is a part of the
// tables, picked by hand: it takes the drawn one's place and the rest of the page stays.
#pragma once
#include "vk_drawing.h"

namespace vg {
enum PagePart { PG_LAMP, PG_GRILLE, PG_FRONT, PG_REAR, PG_TAIL, PG_PARTS };
constexpr int kOwnPart = 248;                                     // from here up a part's number means the page's own
inline int ownPart(int v) { return v >= kOwnPart ? 255 - v : -1; }

int pageParam(int part);                                          // PagePart -> ParamId
int pageAlternatives(int page, int part);                         // how many the page holds (at least 1 where it holds any)
int pageClass(int page);                                          // the class (designName) it was drawn for
const std::vector<int>& pagesOfClass(int cls);
const std::vector<uint8_t>& carLamp(const Spec& s);               // the lamp a car wears: its own or its page's (.vfar bytes)
// what a page lets chance decide: a choice from a list, or a slider moved by up to `d` either way
struct PageChoice { int param; std::vector<int> v; float d; };
const std::vector<PageChoice>& pageChoices(int page);
int activePage(const Spec& s);                                     // the page the car wears, 0: none (another body was picked, or it never had one)
void leavePage(Spec& s);                                           // the page's own parts become the class's parts from the tables; the rest stays
int pageFaults();                                                 // lines that could not be read so far (0 unless a page is wrong)
const std::string& pageColours(int page);                         // which set of paints suits it
}  // namespace vg
