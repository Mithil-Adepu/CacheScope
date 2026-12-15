#include "cachescope/trace.hpp"

#include <limits>
#include <stdexcept>

namespace cachescope {

std::vector<MemoryAccess> make_matrix_trace(std::size_t dimension,
                                            std::size_t element_size,
                                            bool row_major_traversal) {
    if (dimension == 0 || element_size == 0) {
        throw std::invalid_argument("Matrix dimension and element size must be positive");
    }
    if (dimension > std::numeric_limits<std::size_t>::max() / dimension ||
        dimension * dimension > std::numeric_limits<std::size_t>::max() / element_size) {
        throw std::overflow_error("Matrix trace address range overflows size_t");
    }

    std::vector<MemoryAccess> trace;
    trace.reserve(dimension * dimension);

    // C/C++ two-dimensional arrays are laid out in row-major order.
    for (std::size_t outer = 0; outer < dimension; ++outer) {
        for (std::size_t inner = 0; inner < dimension; ++inner) {
            const auto row = row_major_traversal ? outer : inner;
            const auto col = row_major_traversal ? inner : outer;
            const auto element_index = row * dimension + col;
            const auto address = static_cast<std::uint64_t>(element_index * element_size);
            trace.push_back({address, AccessType::Read});
        }
    }
    return trace;
}

} // namespace cachescope
