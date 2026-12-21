
#ifndef WINLAND_UTIL_FLAG_H_
#define WINLAND_UTIL_FLAG_H_

#include <compare>
#include <concepts>
#include <cstdint>
#include <type_traits>

namespace NC::Winland {
template <typename T>
concept EnumType = std::is_enum_v<T>;

template <typename T>
concept BitwiseEnum = EnumType<T>;

template <EnumType T> class Flag {
public:
  using Underlying = std::underlying_type_t<T>;

  constexpr Flag() noexcept = default;
  constexpr Flag(T flag) noexcept : value_(static_cast<Underlying>(flag)) {}
  constexpr explicit Flag(Underlying raw) noexcept : value_(raw) {}

  // Queries & helpers
  constexpr bool HasAll(Flag other) const noexcept {
    return (value_ & other.value_) == other.value_;
  }
  constexpr bool HasAny(Flag other) const noexcept {
    return (value_ & other.value_) != 0;
  }
  constexpr Flag &Set(Flag other) noexcept {
    value_ |= other.value_;
    return *this;
  }
  constexpr Flag &Clear(Flag other) noexcept {
    value_ &= static_cast<Underlying>(~other.value_);
    return *this;
  }
  constexpr Flag &Toggle(Flag other) noexcept {
    value_ ^= other.value_;
    return *this;
  }

  // Symmetric bitwise operators (handles Flag|Flag, Flag|T, and T|Flag)
  friend constexpr Flag operator|(Flag lhs, Flag rhs) noexcept {
    return Flag(static_cast<Underlying>(lhs.value_ | rhs.value_));
  }
  friend constexpr Flag operator&(Flag lhs, Flag rhs) noexcept {
    return Flag(static_cast<Underlying>(lhs.value_ & rhs.value_));
  }
  friend constexpr Flag operator^(Flag lhs, Flag rhs) noexcept {
    return Flag(static_cast<Underlying>(lhs.value_ ^ rhs.value_));
  }
  constexpr Flag operator~() const noexcept {
    return Flag(static_cast<Underlying>(~value_));
  }

  constexpr Flag &operator|=(Flag other) noexcept {
    value_ |= other.value_;
    return *this;
  }
  constexpr Flag &operator&=(Flag other) noexcept {
    value_ &= other.value_;
    return *this;
  }
  constexpr Flag &operator^=(Flag other) noexcept {
    value_ ^= other.value_;
    return *this;
  }

  // Conversions & defaulted C++20 comparisons
  constexpr explicit operator bool() const noexcept { return value_ != 0; }
  constexpr Underlying Raw() const noexcept { return value_; }

  friend constexpr auto operator<=>(Flag, Flag) noexcept = default;

private:
  Underlying value_ = 0;
};

// Concept-constrained free operators for T | T
template <BitwiseEnum T> constexpr Flag<T> operator|(T lhs, T rhs) noexcept {
  return Flag<T>(lhs) | rhs;
}

template <BitwiseEnum T> constexpr Flag<T> operator&(T lhs, T rhs) noexcept {
  return Flag<T>(lhs) & rhs;
}

template <BitwiseEnum T> constexpr Flag<T> operator^(T lhs, T rhs) noexcept {
  return Flag<T>(lhs) ^ rhs;
}

template <BitwiseEnum T> constexpr Flag<T> operator~(T val) noexcept {
  return ~Flag<T>(val);
}

} // namespace NC::Winland

#endif
