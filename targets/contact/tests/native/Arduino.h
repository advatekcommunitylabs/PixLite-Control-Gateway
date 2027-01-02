#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <type_traits>

#define F(value) value

// Host-only declaration: address parsing is not part of these codec tests.
class IPAddress { public: bool fromString(const char *); };

inline size_t arduinoHostStrlcpy(char *dst, const char *src, size_t capacity) {
  const size_t size = strlen(src);
  if (capacity) {
    const size_t count = size < capacity - 1 ? size : capacity - 1;
    memcpy(dst, src, count);
    dst[count] = 0;
  }
  return size;
}
#define strlcpy arduinoHostStrlcpy

class String {
 public:
  String() = default;
  String(const char *value) : value_(value ? value : "") {}
  template <class T, typename = std::enable_if_t<std::is_integral_v<T>>>
  explicit String(T value) : value_(std::to_string(value)) {}
  const char *c_str() const { return value_.c_str(); }

  String &operator+=(const String &value) {
    value_ += value.value_;
    return *this;
  }
  friend String operator+(String left, const String &right) { return left += right; }

  void reserve(size_t capacity) { value_.reserve(capacity); }
  String &operator+=(char value) {
    value_ += value;
    return *this;
  }

 private:
  std::string value_;
};
