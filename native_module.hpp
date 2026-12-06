#pragma once
#include "native_values.hpp"
#include "native_abi.hpp"
struct NativeHost {fs::path source;function<V(V,A)> invoke;};
struct NativeModule {shared_ptr<void> lifetime;map<string,V> functions;function<void(V)> enter;function<void()> leave;};
