// vk_form.h - drawn body forms: the lines a car is recognised by (side view, plan, nose, tail, glasshouse) as curves in
// metres. A form replaces the style's template of proportions; the recipe's sliders then move the drawn car.
#pragma once
#include "vehgen.h"
#include "vk_bsurf.h"
#include "vk_drawing.h"

namespace vg {
constexpr int FORM_COUNT = 23;      // with 0, "none"
// The car has drawn lines: its own, or a form from the table.
inline bool hasForm(const Spec& s) { return (s.drawing && s.drawing->hasForm) || (s.geti(P_FORM) > 0 && s.geti(P_FORM) < FORM_COUNT); }

// The archetype the solver starts from for the recipe's form (P_FORM > 0), mixed with its second form. `donor`: kit body whose ride travel applies.
gen::Archetype formArchetype(const Spec& s, int* donor);
float formArchGap(const Spec& s);   // nominal gap of the mixed form, without building its curves
const Form& formAt(int i);      // the lines of an entry of the table, for drawings that start from one
// Lays the form's curves over a design that was resolved from `cfg`, its archetype moved by the sliders of `s`.
void applyForm(gen::Design& d, const gen::Archetype& cfg, const Spec& s);
}  // namespace vg
