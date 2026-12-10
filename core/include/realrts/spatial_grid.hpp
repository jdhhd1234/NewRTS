#pragma once

#include "realrts/active_table.hpp"
#include "realrts/common_types.hpp"

#include <vector>

namespace rts {

// 동적 부대 인덱스 (CSR 형태 균일 격자). 키는 전장 좌표에서 계산하며 지도 청크와 독립이다.
struct SpatialGridData {
    double originX = 0.0;
    double originY = 0.0;
    double cellSize = 100'000.0;
    int cellsPerSide = 1;
    std::vector<std::uint32_t> cellStart;  // 크기 = 셀 수 + 1
    std::vector<std::uint32_t> rows;       // 셀별로 정렬된 활성 행 번호
    std::vector<std::uint32_t> cellOfRow;  // 재구성용 스크래치 (용량 재사용)
    std::vector<std::uint32_t> cellFill;
};

class SpatialGrid {
public:
    void configure(double originX, double originY, double extent, double cellSize);
    void rebuild(const ActiveColumns& cols);
    // 반경 안의 활성 행을 out 에 추가한다 (거리 검사 포함)
    void queryRadius(const ActiveColumns& cols, double x, double y, double radius,
                     std::vector<std::uint32_t>& out) const;

private:
    int cellIndex(double x, double y) const;

    SpatialGridData data_;
};

}  // namespace rts
