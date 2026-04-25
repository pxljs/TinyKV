add_executable(bench_particles bench_particles.cpp)

target_link_libraries(bench_particles PRIVATE TinyKV_lib benchmark::benchmark)

apply_my_compile_settings(bench_particles)

if(MSVC)
    target_compile_options(bench_particles PRIVATE /arch:AVX2)
endif()