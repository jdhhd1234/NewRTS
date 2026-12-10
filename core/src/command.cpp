#include "realrts/command.hpp"

namespace rts {

std::uint64_t CommandQueue::push(Command command)
{
    command.seq = nextSeq_++;
    pending_.push_back(command);
    return command.seq;
}

void CommandQueue::drainInto(std::vector<Command>& out)
{
    out.insert(out.end(), pending_.begin(), pending_.end());
    pending_.clear();
}

}  // namespace rts
