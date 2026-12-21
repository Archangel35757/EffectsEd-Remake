// Editor-only scene snapshot. No changes to the Raven .efx runtime format.
#pragma once
#include "efx/layout.h"

namespace efx::project {
struct Scene {
    std::string effectPath;
    layout::Settings environment;
};
std::string writeScene(const Scene& scene);
bool readScene(const std::string& text, Scene& result);
// Restore only scene-owned fields, never application paths, UI prefs or backend.
void applyScene(const Scene& scene, layout::Settings& current);
}
