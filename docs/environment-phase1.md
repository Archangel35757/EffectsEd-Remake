# Environment Surface — Phase 1

Base: experimental, Build #70. Phase 1 establishes the editor controls and scene
persistence without changing Raven's `.efx` format or the SOF2 particle runtime.

## Environment Surface Settings
- Terrain and Sky / Liquid and Sky radio buttons select the surface class. Solid presets: neutral/custom, dirt, grass, ice,
  rock, sand, snow. Liquid presets: water, lava, acid, toxic sludge, sewage.
- Presets select a built-in texture and its default colour immediately. Optional
  custom shader/texture and colour override remain available. Selecting a preset
  again clears those overrides. Advanced liquid shaders, animated motion,
  heightmaps and deformable layers are not implemented here.
- Liquid environment types: ocean, lake, pond/pool, river, stream, waterfall.
  The Dynamics tab limits motion choices to that environment (out at sea or
  shoreline for ocean; still/ripples for lake or pool; flowing for river/stream;
  falling for waterfall). All still use the existing planar mesh in this phase.
- The geometry, appearance and dynamics controls edit one live-preview draft.
  Cancel restores previous settings and camera. Invalid/oversized mesh dimensions cannot be applied.
- Draw Environment is a single visibility toggle, mutually exclusive with legacy
  Draw Room / Floor Only. The settings dialog chooses terrain or liquid.
- Build #72: restore black below the sky hemisphere; no extended terrain apron.
  Hide terrain/room grid backfaces and terrain underside in the editor. Future
  underwater preview will explicitly draw the appropriate liquid underside.
  Room lighting is independent of the outdoor sun. Mute and distance-fade grid
  lines; keep world-scale spacing and brick/tile appearance. Natural textures
  use a less repetitive procedural pattern. Frame Scene frames authored bounds
  (not sky) from an elevated angle.
- The sun has a bright opaque core and softer radial halo; no liquid reflection
  simulation is asserted in this phase.
- Fresh installations prefer OpenGL 3.3. Saved explicit D3D11 preferences and
  renderer fallback are retained. D3D11 does not gain advanced terrain preview
  support in this phase.

## Ocean references
Only water + ocean displays the WMO sea state (0–9). The significant wave-height
reference follows WMO Code Table 3700:
https://www.nodc.noaa.gov/gtspp/document/codetbls/wmocodes/table3700.html

Illustrative wind bands are authoring guidance derived from the NOAA
wind/wave reference rather than official WMO wind-speed thresholds:
https://www.weather.gov/pqr/beaufort

Sea state can depend on swell, wind history, fetch and currents. No automatic
wind change is made. Current horizontal global wind excludes local zones and
vertical airflow. Conversion is based on 35 units/m for STAR WARS; 16 units/ft
for SOF2 and 8 units/ft for Radiant, keeping legacy grid/ruler sizes untouched.
Green = within reference; amber = outside but within 2 knots or 20% of the
nearest bound (whichever is larger); red = further outside. State 9 has no upper
reference limit.

## Editor scene foundation
File > Save Scene (.efxscn) writes the preview environment, solar, grid, wind,
scale and orientation settings and a reference to the separately saved .efx.
Relative effect paths are used when the filesystem permits; otherwise absolute
paths. Save the effect before saving its scene. Scene Save does not alter the
effect file. File > Open Scene or dropping an .efxscn loads the referenced effect
and restores the editor context. App preferences, asset paths, and renderer are
not embedded in scene files. The scene has a simple EFXSCN identification line,
named settings, default values for missing settings, and skips unknown settings;
no version counter. This phase supports one effect reference, not a collection
of placed models or multiple effect placements. Those expand in later phases.

## Manual beta-test priorities
1. Start with a clean settings file: OpenGL preferred; saved explicit D3D11
   still usable; old .efx content opens unchanged.
2. Verify terrain/ liquid/ legacy Room/ Floor Only mutual exclusion and that
   Nothing keeps requested grid/rulers. Compare #70 at all world scales.
3. Select every preset and confirm immediate texture and colour; shader and manual colours
   remain overrideable. Cancel leaves original settings intact.
4. Select water + ocean: code 0–9; wind references in knots and units/s;
   green/amber/red match actual global wind, without changing wind settings.
   Select lake, stream, lava etc.: WMO control disappears.
5. Save an .efx, save .efxscn, change surface and lighting, then reopen the
   scene. Check restored settings and independent .efx. Move both together and
   verify relative reference. Missing/invalid references must report error.
6. Check the sun visibility at high and low elevations and left/right sweep.
   Visual validation still requires the Windows preview.

Later: shader-driven fluid dynamics, waterfall geometry and MD3 confinement,
shoreline breaking waves, map/shader/model/PK3 export, deformable snow/mud/sand,
Rend2 integration. Fire and fireworks are explicitly deferred.
