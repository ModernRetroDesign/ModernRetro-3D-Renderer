# Renderer debugging

Open Graphics in a running demo or console session. The panel shows the GPU, API and format support, active settings source, quality, PBR, lighting overrides, shadow quality, exposure, tone mapping, bloom, fog, reflections, particle budget and hardware ray-tracing feature flags. F1 controls the normal application overlays.

Diagnostics include surface normals, roughness, metallic, albedo, depth, shadow visibility, direct-light influence and HDR brightness. Each uses real shader inputs or sampled hardware resources. The panel lists material factors, draws, lights, image allocation bytes and supported GPU pass timings.

The pinned glslang tool compiles tracked GLSL into embedded SPIR-V and development copies under the executable's `shaders/` directory. The advanced shader family shares a fixed descriptor and push-constant layout. Runtime switches use uniforms and a bounded set of pipelines. A shared Vulkan pipeline cache is reused during creation. Reload advanced shaders waits for the GPU and stages replacements. A malformed SPIR-V file preserves the working pipelines. Shader interface changes require a matching code rebuild.

Debug builds use installed Khronos validation, including synchronization validation in the verification environment. CTest suppresses implicit overlay layers and enables background SDL joystick events for virtual-device tests. The graphics test writes `graphics-showroom.png` into its working build directory for inspection. [Build and test commands](Building.md)
