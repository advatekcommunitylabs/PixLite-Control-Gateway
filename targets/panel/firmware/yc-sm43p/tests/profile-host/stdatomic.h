#pragma once
#ifndef PROFILE_HOST_STDATOMIC_H
#define PROFILE_HOST_STDATOMIC_H
#include <stdbool.h>
typedef bool atomic_bool;
typedef unsigned atomic_uint;
typedef bool atomic_flag;
#define ATOMIC_FLAG_INIT false
static inline bool atomic_flag_test_and_set(atomic_flag *flag) {
    const bool previous = *flag;
    *flag = true;
    return previous;
}
#define atomic_flag_clear(target) (*(target) = false)
#define atomic_store(target, value) (*(target) = (value))
#define atomic_load(target) (*(target))
#define atomic_fetch_add(target, value) (*(target) += (value))
#define atomic_fetch_sub(target, value) (*(target) -= (value))
static inline bool atomic_exchange(atomic_bool *target, bool value) {
    const bool previous = *target;
    *target = value;
    return previous;
}
#endif
