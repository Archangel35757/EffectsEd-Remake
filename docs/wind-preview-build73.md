# Build 73 — wind preview and local zones

The .efx schema is unchanged: a segment's existing affected-by-wind flag and percentage range alone govern its wind response. The obsolete global preview toggle is ignored when loading old settings. Stock OpenJK behavior is not changed by this editor release.

Global wind retains its existing advection contract. Local wind uses a persistent velocity contribution, initially sampled at birth, relaxing toward local flow with a 0.35-second time constant. When local flow is absent, the acquired contribution decays with a one-second ambient drag time constant rather than vanishing at the boundary. These are preview defaults, not new .efx parameters. Actual collision response still uses world velocity. Native paths use fixed 120 Hz sampling independent of rendering.

Cylinders have distinct side-wall and end-cap blend widths, applied to the full velocity vector. Old saved cylinders retain their radial width and default to zero axial blend; cap widths are appended to the existing settings record. Axial Wall Falloff is an additional smooth taper across the outer quarter of the radius, distinct from the common side-wall blend. AABB remains a native strict-containment zone with constant wind, not a collision volume.

Wind graphs sample the solver at mid-height across radius and at core radius along the cylinder. A separate boundary illustration and attenuation graph expose blend widths. The live history checkbox is beside its graph; samples are at 10 Hz. Local graphs show relative strength, global graphs display game units/s and knots. Maximum Wind is a conservative upper bound across enabled zones, not an instantaneous vector sum. Preset display is inferred from the preset-controlled airflow values and profiles, not from zone name.

The pennant width is transported between fabric segments to reduce orientation flips. The camera dolly retains the legacy near speed and extends to 8000 units within the existing 10000-unit far plane. The artist should verify both in the Windows GUI.
