# Build 75 — celestial environment preview

The Sun and Sky Settings dialog now has framed Suns, Sky and Moons sheets, with two independently authored suns and three moons. The first sun is enabled by default. Elevation is -30 to +90 degrees, with independent compass angle, angular size, color, brightness, halo strength and Gaussian edge blur; moons add a full 0–360 degree phase cycle. Enable/Hide are linked; manually Hide removes the visual body and its glow but preserves physical lighting and occlusion. Ambient illumination is shared.

Back-to-front order is Sun 2, Sun 1, Moon 3, Moon 2, Moon 1. The continuous GPU angular shader clips the visible sky at the world horizon and composites the lunar terminator and procedural albedo over distant objects. Eclipse light attenuation uses a deterministic 40×40 projected-disc integration, with union of foreground discs. This is an artist preview, not orbital dynamics or a physically exact scattering model. Sky brightness fades through twilight, with theme sky colors preserved. Terrain direct colors are summed in linear light; water adds a specular highlight per body based on the surface normal. The old ring-based sun mesh is no longer used by the viewport.

Settings are stored in the editor/scene file, not in .efx. Legacy scene sun settings migrate automatically. Scene Reset restores the defaults.

Beta checklist: both renderers; sun at 90°, partial/fully hidden sunsets; smooth edge and glow at different sizes; hide/enable behavior; all four moon phase landmarks; matching discs for total eclipses, offset discs for partial eclipses; nearer/moon order; additive colored illumination and water reflections; scene save/load and Reset Scene. Visual behavior and shader runtime compilation require Windows testing.
