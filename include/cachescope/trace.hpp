#pragma once

#include "cachescope/cache.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cachescope {

struct MemoryAccess {
    std::uint64_t address{0};
    AccessType type{AccessType::Read};
};

std::vector<MemoryAccess> make_matrix_trace(std::size_t dimension,
                                            std::size_t element_size,
                                            bool row_major_traversal);

} // namespace cachescope
