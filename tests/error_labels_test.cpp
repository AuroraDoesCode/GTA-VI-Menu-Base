#include "core/native_invoker.hpp"
#include <string_view>
using aurora::native::Error;
using aurora::native::error_name;
using namespace std::literals;
static_assert(error_name(Error::ok) == "ok"sv);
static_assert(error_name(Error::disabled) == "disabled"sv);
static_assert(error_name(Error::wrong_thread) == "wrong_thread"sv);
static_assert(error_name(Error::argument_overflow) == "argument_overflow"sv);
static_assert(error_name(Error::unknown_hash) == "unknown_hash"sv);
static_assert(error_name(Error::backend_fault) == "backend_fault"sv);
static_assert(error_name(Error::reentrant) == "reentrant"sv);
static_assert(error_name(static_cast<Error>(-1)) == "unrecognised_error"sv);
int main() {}
