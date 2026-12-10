#include "realrts/spatial_grid.hpp"

#include <algorithm>
#include <cmath>

namespace rts {

void SpatialGrid::configure(double originX, double originY, double extent, double cellSize)
{
    data_.originX = originX;
    data_.originY = originY;
    data_.cellSize = cellSize;
    data_.cellsPerSide = std::max(1, static_cast<int>(std::ceil(extent / cellSize)));
    data_.cellStart.assign(static_cast<std::size_t>(data_.cellsPerSide) * data_.cellsPerSide + 1, 0);
}

int SpatialGrid::cellIndex(double x, double y) const
{
    const int last = data_.cellsPerSide - 1;
    const int cx = std::clamp(static_cast<int>(std::floor((x - data_.originX) / data_.cellSize)), 0, last);
    const int cy = std::clamp(static_cast<int>(std::floor((y - data_.originY) / data_.cellSize)), 0, last);
    return cy * data_.cellsPerSide + cx;
}

void SpatialGrid::rebuild(const ActiveColumns& cols)
{
    const std::size_t rowCount = cols.unit.size();
    std::fill(data_.cellStart.begin(), data_.cellStart.end(), 0u);
    data_.cellOfRow.resize(rowCount);
    for (std::size_t row = 0; row < rowCount; ++row) {
        const int cell = cellIndex(cols.posX[row], cols.posY[row]);
        data_.cellOfRow[row] = static_cast<std::uint32_t>(cell);
        ++data_.cellStart[static_cast<std::size_t>(cell) + 1];
    }
    for (std::size_t c = 1; c < data_.cellStart.size(); ++c) {
        data_.cellStart[c] += data_.cellStart[c - 1];
    }
    data_.rows.resize(rowCount);
    data_.cellFill.assign(data_.cellStart.begin(), data_.cellStart.end() - 1);
    for (std::size_t row = 0; row < rowCount; ++row) {
        data_.rows[data_.cellFill[data_.cellOfRow[row]]++] = static_cast<std::uint32_t>(row);
    }
}

void SpatialGrid::queryRadius(const ActiveColumns& cols, double x, double y, double radius,
                              std::vector<std::uint32_t>& out) const
{
    const int last = data_.cellsPerSide - 1;
    const int cx0 = std::clamp(static_cast<int>(std::floor((x - radius - data_.originX) / data_.cellSize)), 0, last);
    const int cx1 = std::clamp(static_cast<int>(std::floor((x + radius - data_.originX) / data_.cellSize)), 0, last);
    const int cy0 = std::clamp(static_cast<int>(std::floor((y - radius - data_.originY) / data_.cellSize)), 0, last);
    const int cy1 = std::clamp(static_cast<int>(std::floor((y + radius - data_.originY) / data_.cellSize)), 0, last);
    const double r2 = radius * radius;
    for (int cy = cy0; cy <= cy1; ++cy) {
        for (int cx = cx0; cx <= cx1; ++cx) {
            const auto cell = static_cast<std::size_t>(cy * data_.cellsPerSide + cx);
            for (std::uint32_t k = data_.cellStart[cell]; k < data_.cellStart[cell + 1]; ++k) {
                const std::uint32_t row = data_.rows[k];
                const double dx = cols.posX[row] - x;
                const double dy = cols.posY[row] - y;
                if (dx * dx + dy * dy <= r2) {
                    out.push_back(row);
                }
            }
        }
    }
}

}  // namespace rts
