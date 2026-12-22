// vk_form.h - drawn body forms: the lines a car is recognised by (side view, plan, nose, tail, glasshouse) as curves in
// metres. A form replaces the style's template of proportions; the recipe's sliders then move the drawn car.
#pragma once
#include "vehgen.h"
#include "vk_bsurf.h"

namespace vg {
constexpr int FORM_COUNT = 23;      // with 0, "none"

// The archetype the solver starts from for a form (1 .. FORM_COUNT - 1). `donor`: kit body whose ride travel applies.
const gen::Archetype& formArchetype(int form, int* donor);
// Lays the form's curves over a design that was resolved from `cfg`, its archetype moved by the sliders of `s`.
void applyForm(gen::Design& d, int form, const gen::Archetype& cfg, const Spec& s);
}  // namespace vg
