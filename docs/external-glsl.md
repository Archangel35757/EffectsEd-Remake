# External GLSL — WP1 (developer only)

The experimental OpenGL renderer supports an optional external viewport program.
The distributed glsl/generic.glsl is equivalent to the original embedded shader pair.

1. Extract this build into a separate directory. Create an empty efxed_portable.txt
   beside efxed.exe before launch to isolate settings from other versions.
2. Run and close EffectsED once. In efxed_settings.txt, set renderer=gl3,
   externalGLSL=1 and checkUpdates=0. Do not accept upstream update installations.
3. Launch. Check efxed_start.log for "External GLSL activated".
4. With EffectsED open, edit glsl/generic.glsl in a text editor. As a visible test,
   replace "fragColor = c;" with "fragColor = vec4(c.rgb * vec3(1.0, 0.3, 0.3), c.a);".
   Save. The viewport should become red-tinted without restarting.
5. Introduce an intentional syntax error, save, and verify the last good program
   remains active; the error is logged. Undo the error and save, then undo the tint.
6. Rename generic.glsl temporarily: the built-in shader should return. Restore
   the file to activate the external program again.
7. Exit, set externalGLSL=0, and verify normal behavior. Direct3D ignores the option.

Use the original Vertex and Fragment section markers, GLSL 330 core, attribute
locations 0/1/2 and the existing uniform/varying interface. This file is an
EffectsED program, not a drop-in full Rend2 program. No deformation commands
are implemented by WP1. The normal artist uses the built-in shaders.

The file is checked on the render thread at most four times per second during
frame processing. Changes are detected by modification timestamp and file size.
Only successful compile/link replaces the current shader. File removal restores
the original built-in program. No changes to the application GUI or D3D backend.
