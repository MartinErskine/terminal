// Linux port shim: LibraryIncludes.h replacement for the portable engine.
#pragma once

#include <climits>
#include <cwchar>
#include <cwctype>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <list>
#include <map>
#include <memory_resource>
#include <memory>
#include <mutex>
#include <new>
#include <numeric>
#include <optional>
#include <queue>
#include <regex>
#include <set>
#include <shared_mutex>
#include <span>
#include <stdexcept>
#include <string_view>
#include <string>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <wil_shim.h>

#include <gsl/narrow>
#include <gsl/util>
#include <gsl/pointers>

// Chromium Numerics (safe math)
#include <base/numerics/safe_math.h>

#define ENABLE_INTSAFE_SIGNED_FUNCTIONS
#include <intsafe.h>

#include <fmt/core.h>
#include <fmt/compile.h>
#include <fmt/xchar.h>

#define USE_INTERVAL_TREE_NAMESPACE
#include <IntervalTree.h>

#include <sal.h>

// TIL - Terminal Implementation Library
#ifndef BLOCK_TIL
#include "til.h"
#endif

// wil::str_printf definition now lives in wil_shim.h


// extra port helpers used by the shim
namespace wistd
{
    template<typename T, typename D>
    using unique_ptr = std::unique_ptr<T, D>;
}

namespace wil
{
    template<typename CloseFn, CloseFn closeFn>
    struct function_deleter
    {
        void operator()(auto* p) const noexcept
        {
            if (p)
            {
                closeFn(p);
            }
        }
    };
}
