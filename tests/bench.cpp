// 틱 성능 계측 (Godot 없이). 사용법: realrts_bench [branching=5] [ticks=300]
#include "realrts/scenario.hpp"
#include "realrts/simulation.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace {

struct Percentiles {
    double p50 = 0.0;
    double p95 = 0.0;
    double max = 0.0;
};

class TickProfiler {
public:
    void record(double micros) { samples_.push_back(micros); }
    Percentiles summarize()
    {
        Percentiles out;
        if (samples_.empty()) {
            return out;
        }
        std::sort(samples_.begin(), samples_.end());
        out.p50 = samples_[samples_.size() / 2];
        out.p95 = samples_[samples_.size() * 95 / 100];
        out.max = samples_.back();
        samples_.clear();
        return out;
    }

private:
    std::vector<double> samples_;
};

void report(const char* phase, Percentiles p, const rts::Simulation& sim)
{
    std::cout << phase << ": p50=" << p.p50 << "us p95=" << p.p95 << "us max=" << p.max
              << "us active_rows=" << sim.world().active.size()
              << " merges=" << sim.world().lodStats.totalMerges << " splits=" << sim.world().lodStats.totalSplits
              << '\n';
}

}  // namespace

int main(int argc, char** argv)
{
    const int branching = argc > 1 ? std::stoi(argv[1]) : 5;
    const int ticks = argc > 2 ? std::stoi(argv[2]) : 300;

    rts::ScenarioConfig scenario;
    scenario.branching = branching;
    rts::ScenarioResult result;
    rts::ScenarioBuilder builder;
    std::string error;
    if (!builder.build(scenario, nullptr, result, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    const std::size_t companies = result.orbat.leafIds.size();
    const std::size_t units = result.orbat.nodes.size();
    rts::SimConfig config;
    config.lod.maxMergesPerTick = 256;
    rts::Simulation sim(config);
    if (!sim.loadScenario(std::move(result.orbat), result.initialRows, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    std::cout << "units=" << units << " companies=" << companies << '\n';

    TickProfiler profiler;
    // 1) 모든 중대 개별 이동
    sim.lodConfig().autoMerge = false;
    for (const rts::UnitId root : sim.world().orbat.roots) {
        const rts::UnitView v = sim.currentSnapshot().units[root];
        sim.issueMove(root, {v.x, v.y + 200'000.0});
    }
    for (int k = 0; k < ticks; ++k) {
        sim.step();
        profiler.record(sim.lastStepMicros());
    }
    report("individual-moving", profiler.summarize(), sim);

    // 2) 대량 집계 전환
    sim.lodConfig().autoMerge = true;
    for (int k = 0; k < ticks * 2; ++k) {
        sim.step();
        profiler.record(sim.lastStepMicros());
    }
    report("mass-merge", profiler.summarize(), sim);

    // 3) 집계 상태 유지
    for (int k = 0; k < ticks; ++k) {
        sim.step();
        profiler.record(sim.lastStepMicros());
    }
    report("aggregated-idle", profiler.summarize(), sim);

    std::string invariantError;
    const bool ok = sim.checkInvariants(invariantError);
    std::cout << "invariants=" << (ok ? "ok" : invariantError) << '\n';
    return ok ? 0 : 1;
}
