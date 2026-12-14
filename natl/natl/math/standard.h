#pragma once

//@begin_non_modules
//own
#include "../util/compilerDependent.h"
//@end_non_modules

//own
#include "../util/basicTypes.h"
#include "../util/limits.h"
#include "../util/typeTraits.h"
//@export
namespace natl::math {
	//abs
	template<typename NumericType>
		requires(IsBuiltInNumericC<Decay<NumericType>>)
	NATL_FORCE_INLINE constexpr Decay<NumericType> abs(const NumericType value) noexcept {
		using namespace natl::literals;
		using decayed_type = Decay<NumericType>;
		if constexpr (IsBuiltInSignedIntegerC<decayed_type>) {
			constexpr NumericType mask = Limits<decayed_type>::max() >> 1;
			return value & mask;
		} else if constexpr (IsBuiltInFloatingPointC<decayed_type>) {
			if constexpr (sizeof(NumericType) == sizeof(f32)) {
				return bitCast<f32, ui32>(bitCast<ui32, f32>(value) & 0x7FFFFFFF_ui32);
			} else {
				return bitCast<f64, ui64>(bitCast<ui64, f64>(value) & 0x7FFFFFFFFFFFFFFF_ui64);
			}
		} else {
			return value;
		}
	}
	template<typename UnsignedInteger>
		requires(IsBuiltInUnsignedIntegerC<UnsignedInteger>)
	constexpr UnsignedInteger divCeil(UnsignedInteger value, UnsignedInteger divisor) noexcept {
		return value / divisor + UnsignedInteger(value % divisor != UnsignedInteger(0));
	}
} //namespace natl::math
