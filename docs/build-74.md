# Build 74 — artist feedback and clean scene reset

File > Reset Scene confirms the reset, and uses the existing save/discard/cancel path for a dirty active document. It clears only that document and resets the shared preview environment; other documents, selected world scale, game paths, theme, UI layout and recent files are retained. All global winds are disabled after reset; their parameter defaults are retained. No .efx schema changes.

Wind controls reuse the segment editor's up/down spinner, including click, accelerated hold, and right-click on the down arrow to reset to zero when the range permits. Cylinder and box diagrams are projected primitives; blend attenuation and velocity graphs remain quantitative 2D plots. Sign-aware airflow icons have disconnected arrow shafts. Global and nested property tabs use the common theme and framed content layout.

The pennant remains a bounded diagnostic fabric: both hoist ends remain fixed, the upper edge preserves length, gravity and combined spatial wind remain active. Two traveling waves with speed-dependent frequency and saturating tail amplitude replace the overly damped high-speed flutter. Coefficients require visual beta tuning. The pennant now writes depth; rulers are submitted as depth-tested world-space strokes and billboard vector digits, rather than post-render UI overlay.

Windows 7/8.1 x64 validation: check Reset Scene with dirty and clean documents, switching tabs and cancelling; spinner repeat/reset; narrow dialogs and nested tabs; zone dimensions and signed airflow diagrams; ruler occlusion while orbiting; flag motion at calm, moderate and strong constant wind, then vortex and combined fields.
