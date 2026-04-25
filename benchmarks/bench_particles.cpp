#include <benchmark/benchmark.h>
#include <vector>
#include <random>

struct Particle {
    float x, y, z;
    float vx, vy, vz;
    float r, g, b, a;
    float radius;
    int id;
};

struct ParticleSystemSoA {
    std::vector<float> x, y, z;
    std::vector<float> vx, vy, vz;
    std::vector<float> r, g, b, a;
    std::vector<float> radius;
    std::vector<int> id;

    ParticleSystemSoA(int count) :
    x(count), y(count), z(count),
    vx(count), vy(count), vz(count),
    r(count), g(count), b(count), a(count),
    radius(count), id(count) {}
};

void UpdatePaticlesSoA(ParticleSystemSoA& ps) {
    const size_t count = ps.x.size();
    for(size_t i = 0; i < count ;i++){
        ps.x[i] += ps.vx[i];
        ps.y[i] += ps.vy[i];
        ps.z[i] += ps.vz[i];
    }
}

void UpdatePaticlesOOP(std::vector<Particle>& particles) {
    for(auto& p : particles){
        p.x += p.vx;
        p.y += p.vy;
        p.z += p.vz;
    }
}

static void BM_ParticleUpdate_OOP(benchmark::State& state) {
    const int count = 1000000;
    std::vector<Particle> particles(count);

    // 初始化一些随机速度
    for (auto& p : particles) {
        p.vx = 0.1f;
        p.vy = 0.2f;
        p.vz = 0.3f;
    }

    for(auto _ : state) {
        UpdatePaticlesOOP(particles);
        // 防止编译器把整个循环优化掉
        benchmark::DoNotOptimize(particles.data());
    }

    // 记录每秒处理的粒子数
    state.SetItemsProcessed(state.iterations() * count);
}

static void BM_ParticleUpdate_SoA(benchmark::State& state) {
    const int count = 1000000;
    ParticleSystemSoA ps(count);

    // 初始化
    for(int i = 0;i < count ;i++){
        ps.vx[i] = 0.1f;
        ps.vy[i] = 0.2f;
        ps.vz[i] = 0.3f;
    }

    for(auto _ : state) {
        UpdatePaticlesSoA(ps);
        benchmark::DoNotOptimize(ps.x.data());
    }

    state.SetItemsProcessed(state.iterations() * count);
}

// 注册测试
BENCHMARK(BM_ParticleUpdate_OOP)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_ParticleUpdate_SoA)->Unit(benchmark::kMillisecond);

// Benchmark 的 main 函数入口
BENCHMARK_MAIN();