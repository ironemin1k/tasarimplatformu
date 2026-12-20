// vg_parts.h - internal: wheels and attached parts
#pragma once
#include "vg_body.h"
namespace vg {
void buildWheel(Builder& W, const Spec& s, const Layout& L, int lod);
void buildAttachments(Builder& B, const Spec& s, const Layout& L, const BodyInfo& info, int lod, const GenOptions& opt);
}
