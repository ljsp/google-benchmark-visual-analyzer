#pragma once

#include <tl/expected.hpp>

namespace gbva
{
// std::expected is C++23; switch these aliases to it when the project moves to C++23.
template<class Value, class Error>
using Expected = tl::expected<Value, Error>;

template<class Error>
using Unexpected = tl::unexpected<Error>;
}
