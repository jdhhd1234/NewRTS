// Godot 없이 시뮬레이션 코어를 검증한다 (ARCHIT.md 8장 검증 항목).
#include "realrts/aggregation.hpp"
#include "realrts/entity_registry.hpp"
#include "realrts/map_mesh.hpp"
#include "realrts/scenario.hpp"
#include "realrts/sim_clock.hpp"
#include "realrts/simulation.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace {

struct TestCase {
    const char* name;
    std::function<void()> body;
};

class TestRunner {
public:
    static TestRunner& instance()
    {
        static TestRunner runner;
        return runner;
    }
    void fail(const char* file, int line, const std::string& message)
    {
        ++failures_;
        std::cerr << "  FAIL " << file << ':' << line << "  " << message << '\n';
    }
    int failures() const { return failures_; }

private:
    int failures_ = 0;
};

#define CHECK(cond)                                                                 \
    do {                                                                            \
        if (!(cond)) TestRunner::instance().fail(__FILE__, __LINE__, #cond);        \
    } while (0)

#define CHECK_MSG(cond, msg)                                                        \
    do {                                                                            \
        if (!(cond)) TestRunner::instance().fail(__FILE__, __LINE__, (msg));        \
    } while (0)

using namespace rts;

// 시나리오 로드 헬퍼 (지형 없이 실행)
class SimFixture {
public:
    explicit SimFixture(int branching = 3, SimConfig config = {}) : sim(config)
    {
        ScenarioConfig scenario;
        scenario.branching = branching;
        ScenarioResult result;
        std::string error;
        ScenarioBuilder builder;
        CHECK(builder.build(scenario, nullptr, result, error));
        CHECK_MSG(sim.loadScenario(std::move(result.orbat), result.initialRows, error), error);
    }

    void stepChecked(int ticks)
    {
        for (int k = 0; k < ticks; ++k) {
            sim.step();
            std::string error;
            if (!sim.checkInvariants(error)) {
                CHECK_MSG(false, "invariant at tick " + std::to_string(sim.world().tick) + ": " + error);
                return;
            }
        }
    }

    UnitId firstLeafOf(Side side) const
    {
        for (const UnitId leaf : sim.world().orbat.leafIds) {
            if (sim.world().orbat.nodes[leaf].side == side) {
                return leaf;
            }
        }
        return kNoUnit;
    }

    Simulation sim;
};

void testOrbatIndices()
{
    SimFixture f(2);
    const OrbatQuery q(f.sim.world().orbat);
    // 측마다 1+2+4+8+16+32 = 63
    CHECK(q.size() == 126);
    CHECK(f.sim.world().orbat.leafIds.size() == 64);
    const UnitId root = f.sim.world().orbat.roots[0];
    CHECK(q.node(root).echelon == Echelon::ArmyGroup);
    CHECK(q.node(root).leafCount == 32);
    CHECK(q.node(root).subtreeSize == 63);
    for (const UnitId leaf : q.leaves(root)) {
        CHECK(q.inSubtree(root, leaf));
    }
    const UnitId corps = q.children(root)[1];
    CHECK(q.childContaining(root, q.leaves(corps)[0]) == corps);
}

void testEntityHandles()
{
    EntityRegistry reg;
    const EntityHandle a = reg.create();
    reg.destroy(a);
    const EntityHandle b = reg.create();
    CHECK(a.slot == b.slot);
    CHECK(!reg.isAlive(a));  // 재사용된 슬롯의 오래된 핸들
    CHECK(reg.isAlive(b));

    ActiveTable table;
    table.reset(4);
    for (UnitId u = 0; u < 4; ++u) {
        ActiveRow row;
        row.unit = u;
        row.pos = {static_cast<double>(u), 0.0};
        table.add(row);
    }
    const EntityHandle last = table.handleOfRow(3);
    table.remove(1);  // 마지막 행이 1번 자리로 이동
    CHECK(table.size() == 3);
    CHECK(table.rowOf(UnitId{3}) == 1);
    CHECK(table.rowOf(last) == 1);
    CHECK(table.columns().posX[1] == 3.0);
    CHECK(table.rowOf(UnitId{1}) == -1);
}

void testClockPause()
{
    SimClock clock(TickConfig{0.1, 60.0, 8});
    CHECK(clock.consumeFrame(0.25) == 2);
    clock.setPaused(true);
    CHECK(clock.consumeFrame(5.0) == 0);  // 정지 시간은 누적하지 않는다
    clock.setPaused(false);
    CHECK(clock.consumeFrame(0.06) == 1);  // 남아 있던 0.05 + 0.06
    CHECK(clock.consumeFrame(10.0) == 8);  // 프레임당 상한
    CHECK(clock.consumeFrame(0.0) == 0);
}

void testPausedCommandsApplyInOrder()
{
    SimFixture f;
    f.sim.lodConfig().autoMerge = false;
    const UnitId company = f.firstLeafOf(Side::Blue);
    f.sim.setPaused(true);
    const UnitView before = f.sim.currentSnapshot().units[company];
    CHECK(f.sim.issueMove(company, {before.x + 10'000.0, before.y}));
    CHECK(f.sim.issueMove(company, {before.x, before.y + 20'000.0}));
    CHECK(f.sim.advanceFrame(1.0) == 0);
    CHECK(f.sim.world().tick == 0);
    CHECK(f.sim.commandQueue().pending().size() == 2);
    f.sim.setPaused(false);
    CHECK(f.sim.advanceFrame(0.1) == 1);
    const UnitView after = f.sim.currentSnapshot().units[company];
    // 두 번째 명령이 나중에 적용되어 최종 목표가 된다
    CHECK(std::abs(after.targetX - before.x) < 1e-6);
    CHECK(std::abs(after.targetY - (before.y + 20'000.0)) < 1e-6);
    CHECK((after.flags & kViewMoving) != 0);
}

void testAutoMergeClimbsToArmyGroup()
{
    SimFixture f;
    f.stepChecked(400);
    const WorldState& w = f.sim.world();
    CHECK_MSG(w.active.size() == 2, "active rows: " + std::to_string(w.active.size()));
    CHECK(w.lodStats.supplyInconsistencies == 0);
    for (const UnitId root : w.orbat.roots) {
        CHECK(w.active.rowOf(root) >= 0);
    }
    // 집계 중에도 상위 제대 표시 통계는 중복 합산하지 않는다
    const Snapshot& s = f.sim.currentSnapshot();
    for (const UnitId root : w.orbat.roots) {
        const int row = w.active.rowOf(root);
        CHECK(s.units[root].supply == w.active.columns().supply[static_cast<std::size_t>(row)]);
    }
}

void testUnchangedRoundTrip()
{
    std::vector<LeafState> leaves;
    for (UnitId id = 10; id < 17; ++id) {
        LeafState s;
        s.id = id;
        s.pos = {1000.0 * id + 0.123, -500.0 * id};
        s.target = s.pos;
        s.supply = static_cast<std::int32_t>(40 + id);
        s.maxSupply = 100;
        leaves.push_back(s);
    }
    AggregateRecord rec;
    const ActiveRow row = AggregationService::buildAggregate(3, leaves, 0, rec);
    std::vector<LeafState> restored;
    const RestoreReport report = AggregationService::restoreLeaves(row, rec, nullptr, restored);
    CHECK(report.supplyConsistent);
    CHECK(restored.size() == leaves.size());
    for (std::size_t k = 0; k < leaves.size(); ++k) {
        CHECK(restored[k].id == leaves[k].id);
        CHECK(restored[k].supply == leaves[k].supply);
        CHECK(std::abs(restored[k].pos.x - leaves[k].pos.x) < 1e-6);
        CHECK(std::abs(restored[k].pos.y - leaves[k].pos.y) < 1e-6);
    }
}

void testAggregateUpdateThenRestore()
{
    std::vector<LeafState> leaves;
    const std::int32_t supplies[] = {100, 3, 50, 77, 0};
    for (UnitId id = 0; id < 5; ++id) {
        LeafState s;
        s.id = id;
        s.supply = supplies[id];
        s.maxSupply = 100;
        leaves.push_back(s);
    }
    AggregateRecord rec;
    ActiveRow row = AggregationService::buildAggregate(9, leaves, 0, rec);
    CHECK(row.supply == 230);
    for (const std::int32_t delta : {-37, -230, 41, 270}) {
        ActiveRow changed = row;
        changed.supply = std::clamp(row.supply + delta, 0, row.maxSupply);
        std::vector<LeafState> restored;
        const RestoreReport report = AggregationService::restoreLeaves(changed, rec, nullptr, restored);
        CHECK(report.supplyConsistent);
        std::int64_t sum = 0;
        for (const LeafState& s : restored) {
            CHECK(s.supply >= 0 && s.supply <= s.maxSupply);
            sum += s.supply;
        }
        CHECK_MSG(sum == changed.supply, "delta " + std::to_string(delta));
    }
    // 같은 입력이면 같은 배분 (안정적인 ID 순서)
    std::vector<std::int32_t> a{5, 5, 5};
    std::vector<std::int32_t> b{5, 5, 5};
    const std::vector<std::int32_t> maxima{10, 10, 10};
    CHECK(AggregationService::distributeDelta(a, maxima, 4));
    CHECK(AggregationService::distributeDelta(b, maxima, 4));
    CHECK(a == b);
    CHECK(a[0] == 7 && a[1] == 6 && a[2] == 6);
}

void testIndividualCommandSplitsAggregate()
{
    SimFixture f;
    f.stepChecked(400);
    const UnitId company = f.firstLeafOf(Side::Blue);
    const UnitId root = f.sim.world().orbat.roots[0];
    CHECK(f.sim.world().coverOf[company] == root);
    const UnitView before = f.sim.currentSnapshot().units[company];
    CHECK(f.sim.issueMove(company, {before.x - 30'000.0, before.y}));

    f.stepChecked(1);  // 분해 확정 틱: 명령은 아직 보류
    CHECK(f.sim.world().coverOf[company] == company);
    CHECK(f.sim.world().deferred.size() == 1);
    CHECK((f.sim.currentSnapshot().units[company].flags & kViewMoving) == 0);

    f.stepChecked(1);  // 개별 상태 활성화 다음 틱에 적용
    CHECK(f.sim.world().deferred.empty());
    CHECK((f.sim.currentSnapshot().units[company].flags & kViewMoving) != 0);
    // 분해는 대상 가지만: 형제 대대는 계속 집계 상태로 남아 있다
    const OrbatQuery q(f.sim.world().orbat);
    const UnitId battalion = q.node(company).parent;
    const UnitId brigade = q.node(battalion).parent;
    for (const UnitId sibling : q.children(brigade)) {
        if (sibling != battalion) {
            CHECK(f.sim.world().active.rowOf(sibling) >= 0);
        }
    }
}

void testSaveLoadWhileAggregated()
{
    SimFixture f;
    f.stepChecked(200);
    const UnitId company = f.firstLeafOf(Side::Red);
    const UnitView v = f.sim.currentSnapshot().units[company];
    f.sim.issueMove(company, {v.x + 50'000.0, v.y - 10'000.0});
    f.sim.issueMove(f.sim.world().orbat.roots[0], {-300'000.0, 100'000.0});

    const auto path = std::filesystem::temp_directory_path() / "realrts_test.rsav";
    std::string error;
    CHECK_MSG(f.sim.save(path, error), error);
    f.stepChecked(150);
    const std::uint64_t expected = f.sim.stateHash();

    SimFixture g;
    CHECK_MSG(g.sim.load(path, error), error);
    CHECK(g.sim.commandQueue().pending().size() == 2);
    g.stepChecked(150);
    CHECK(g.sim.stateHash() == expected);
    std::filesystem::remove(path);
}

void testDeterministicAcrossFramePacing()
{
    // 같은 명령 로그를 서로 다른 프레임 간격(=카메라·렌더 부하 차이)으로 재생
    auto run = [](double frameDelta, bool readSnapshots) {
        SimFixture f;
        const UnitId root = f.sim.world().orbat.roots[0];
        const UnitId company = f.firstLeafOf(Side::Red);
        double checksum = 0.0;
        while (f.sim.world().tick < 600) {
            const std::uint64_t tick = f.sim.world().tick;
            if (tick == 100 && f.sim.commandQueue().pending().empty()) {
                f.sim.issueMove(root, {300'000.0, 150'000.0});
            }
            if (tick == 250 && f.sim.commandQueue().pending().size() < 1) {
                f.sim.issueMove(company, {700'000.0, 0.0});
            }
            f.sim.advanceFrame(frameDelta);
            if (readSnapshots) {
                for (const UnitView& view : f.sim.currentSnapshot().units) {
                    checksum += view.x * 1e-9;
                }
            }
            if (f.sim.world().tick > 600) {
                break;
            }
        }
        (void)checksum;
        return std::make_pair(f.sim.world().tick, f.sim.stateHash());
    };
    // 명령이 같은 틱에 들어가도록 틱 단위로 정확히 끊어지는 간격만 비교
    const auto a = run(0.1, false);
    const auto b = run(0.05, true);
    CHECK(a.first == b.first);
    CHECK(a.second == b.second);
}

void testContactSplitsAggregates()
{
    SimFixture f;
    f.stepChecked(400);
    CHECK(f.sim.world().active.size() == 2);
    const UnitId blue = f.sim.world().orbat.roots[0];
    const UnitView red = f.sim.currentSnapshot().units[f.sim.world().orbat.roots[1]];
    f.sim.issueMove(blue, {red.x - 150'000.0, red.y});
    f.stepChecked(4000);
    CHECK(f.sim.world().lodStats.totalSplits > 0);
    CHECK(f.sim.world().active.size() > 2);
    CHECK(f.sim.world().lodStats.supplyInconsistencies == 0);
}

void testChunkSeams()
{
    // 합성 지형: 원형 섬. 같은 LOD의 이웃 청크 경계 정점이 정확히 일치해야 한다.
    const std::uint32_t cells = 512;
    MapInfo info;
    info.mapId = "test";
    info.mapVersion = 1;
    info.cells = cells;
    info.cellSize = 1000.0;
    info.originX = -256'000.0;
    info.originY = -256'000.0;
    std::vector<std::uint8_t> coverage(cells * cells);
    for (std::uint32_t y = 0; y < cells; ++y) {
        for (std::uint32_t x = 0; x < cells; ++x) {
            const double dx = x - 256.0;
            const double dy = y - 256.0;
            const double d = std::sqrt(dx * dx + dy * dy);
            coverage[y * cells + x] = static_cast<std::uint8_t>(std::clamp(255.0 - (d - 150.0) * 40.0, 0.0, 255.0));
        }
    }
    TerrainGrid terrain;
    terrain.createFromCoverage(info, coverage, 128);
    CHECK(terrain.data().levels.size() == 3);
    CHECK(terrain.isLand({0.0, 0.0}));
    CHECK(!terrain.isLand({-250'000.0, -250'000.0}));

    ChunkMesher mesher(terrain);
    CHECK(mesher.chunksPerSide(0) == 4);
    ChunkMesh left;
    ChunkMesh right;
    CHECK(mesher.build({0, 1, 1}, left));
    CHECK(mesher.build({0, 2, 1}, right));
    CHECK(!left.indices.empty());
    auto borderPoints = [](const ChunkMesh& m, double worldX) {
        std::set<std::pair<long long, long long>> pts;
        for (std::size_t k = 0; k < m.vertices.size(); k += 2) {
            const double x = m.originX + m.vertices[k];
            const double y = m.originY + m.vertices[k + 1];
            if (std::abs(x - worldX) < 1e-3) {
                pts.insert({std::llround(x * 100.0), std::llround(y * 100.0)});
            }
        }
        return pts;
    };
    const double seamX = right.originX;
    const auto a = borderPoints(left, seamX);
    const auto b = borderPoints(right, seamX);
    CHECK(!a.empty());
    CHECK_MSG(a == b, "seam points differ: " + std::to_string(a.size()) + " vs " + std::to_string(b.size()));
}

void testRasterizer()
{
    Ring square;
    square.points = {{0.0, 0.0}, {50.0, 0.0}, {50.0, 100.0}, {0.0, 100.0}};
    Ring hole;
    hole.points = {{10.0, 10.0}, {20.0, 10.0}, {20.0, 20.0}, {10.0, 20.0}};
    const std::vector<Ring> rings{square, hole};
    const auto cov = PolygonRasterizer::rasterize(rings, 0.0, 0.0, 10.0, 10, 4);
    CHECK(cov[0 * 10 + 0] == 255);
    CHECK(cov[1 * 10 + 1] == 0);  // 짝홀 규칙의 구멍
    CHECK(cov[5 * 10 + 4] == 255);
    CHECK(cov[5 * 10 + 5] == 0);
}

}  // namespace

int main()
{
    const std::vector<TestCase> tests{
        {"orbat indices", testOrbatIndices},
        {"entity handles & swap-remove", testEntityHandles},
        {"clock pause", testClockPause},
        {"paused commands apply in order", testPausedCommandsApplyInOrder},
        {"auto merge climbs to army group", testAutoMergeClimbsToArmyGroup},
        {"unchanged round trip", testUnchangedRoundTrip},
        {"aggregate update then restore", testAggregateUpdateThenRestore},
        {"individual command splits aggregate", testIndividualCommandSplitsAggregate},
        {"save/load while aggregated", testSaveLoadWhileAggregated},
        {"deterministic across frame pacing", testDeterministicAcrossFramePacing},
        {"contact splits aggregates", testContactSplitsAggregates},
        {"chunk seams", testChunkSeams},
        {"rasterizer", testRasterizer},
    };
    for (const TestCase& test : tests) {
        const int before = TestRunner::instance().failures();
        test.body();
        std::cout << (TestRunner::instance().failures() == before ? "[ OK ] " : "[FAIL] ") << test.name << '\n';
    }
    const int failures = TestRunner::instance().failures();
    std::cout << (failures == 0 ? "ALL PASSED" : "FAILURES: " + std::to_string(failures)) << '\n';
    return failures == 0 ? 0 : 1;
}
