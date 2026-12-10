#pragma once

#include "realrts/common_types.hpp"

#include <vector>

namespace rts {

enum class CommandType : std::uint8_t { Move = 0, Halt = 1 };

struct Command {
    std::uint64_t seq = 0;  // 입력 순서
    CommandType type = CommandType::Move;
    UnitId unit = kNoUnit;
    double x = 0.0;
    double y = 0.0;
    std::uint64_t issuedTick = 0;
};

// 입력 순서를 보존하는 명령 대기열. 일시정지 중에도 쌓이고 다음 틱에서 소비된다.
class CommandQueue {
public:
    std::uint64_t push(Command command);
    void drainInto(std::vector<Command>& out);  // out 뒤에 추가하고 대기열을 비운다 (용량 유지)

    const std::vector<Command>& pending() const { return pending_; }
    std::vector<Command>& pending() { return pending_; }
    std::uint64_t nextSeq() const { return nextSeq_; }
    void setNextSeq(std::uint64_t seq) { nextSeq_ = seq; }
    void clear() { pending_.clear(); }

private:
    std::vector<Command> pending_;
    std::uint64_t nextSeq_ = 1;
};

}  // namespace rts
