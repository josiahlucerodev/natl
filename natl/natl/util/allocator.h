#pragma once

//@begin_non_modules
//std
#include <memory>

//own
#include "compilerDependent.h"
//@end_non_modules

//own
#include "basicTypes.h"
#include "typeTraits.h"
#include "bits.h"
#include "rawTypeInfo.h"
#include "observerPtr.h"
#include "optionPtr.h"

//@export
namespace natl {
	constexpr inline Size defaultAllocateAlignment = 8;

	enum struct AllocateFlags {
		none = 0,
		zeroed = 1 << 1,
		remappable = 1 << 2,
		largePages = 1 << 3,
	};
	NATL_ADD_BIT_FLAG_OPERATIONS(AllocateFlags);

	template<typename Type>
	struct AllocResult {
	public:
		using value_type = Type;
	public:
		Type* mPtr;
		Size mSize;
	};
	using ByteAllocResult = AllocResult<Byte>;

	constexpr void zeroMemory(Byte* ptr, Size size) noexcept {
		for (Size i = 0; i < size; i++) {
			ptr[i] = Byte(0);
		}
	}
	constexpr void zeroMemory(ByteAllocResult allocResult) noexcept {
		zeroMemory(allocResult.mPtr, allocResult.mSize);
	}

	template<typename Type>
	struct DefaultAllocFunc {
		constexpr static Bool allocatePre(const AllocateFlags flags) noexcept {
			return flags != AllocateFlags::remappable && flags != AllocateFlags::largePages;
		}
		constexpr static Bool alignedAllocatePre(const Size alignment, const AllocateFlags flags) noexcept {
			return flags != AllocateFlags::remappable && flags != AllocateFlags::largePages;
		}
		constexpr static Bool deallocatePre(Type* ptr) noexcept {
			return ptr != nullptr;
		}
		
		constexpr static Bool allocatePost(AllocResult<Type> allocResult, const AllocateFlags flags) noexcept {
			if (!isConstantEvaluated() && allocResult.mPtr != nullptr && flags == AllocateFlags::zeroed) {
				zeroMemory(reinterpret_cast<natl::Byte>(allocResult.mPtr), allocResult.mSize * sizeof(Type));
			}
		}

	};
	

#ifdef NATL_COMPILER_MSVC
#pragma warning(push)
#pragma warning(disable : 4180)
#endif // NATL_COMPILER_MSVC

	template <typename Alloc>
	concept IsAllocatorC = requires(Alloc alloc) {
			typename Alloc::value_type;
			typename Alloc::pointer;
			typename Alloc::const_pointer;
			typename Alloc::reference;
			typename Alloc::const_reference;
			typename Alloc::size_type;
			typename Alloc::difference_type;
			typename Alloc::alloc_result;

			// Allocate and deallocate memory
			{ Alloc::allocate(natl::declval<typename Alloc::size_type>()) } -> natl::SameAs<typename Alloc::alloc_result>;
			{ Alloc::deallocate(natl::declval<typename Alloc::pointer>(), natl::declval<typename Alloc::size_type>()) } -> IsSameC<Bool>;
			{ Alloc::deallocate(natl::declval<typename Alloc::pointer>()) } -> IsSameC<Bool>;
			{ typename Alloc::value_type{} } -> IsSameC<natl::Byte>;
	};
	template<typename Type> constexpr inline Bool IsAllocator = IsAllocatorC<Type>;
	template<typename Type> struct IsAllocatorV : BoolConstant<IsAllocatorC<Type>> {};

	template<typename Alloc, typename Type>
	struct AllocatorTraits {
		using allocator_type = Alloc;

		using value_type = Type;
		using reference = Type&;
		using const_reference = const Type&;
		using pointer = Type*;
		using const_pointer = const Type*;
		using difference_type = PtrDiff;
		using size_type = Size;

		using void_pointer = void*;
		using const_void_pointer = const void*;

		using alloc_result = AllocResult<Type>;
	};

	Byte* stdAlignedAllocate(Size size, Size alignment) noexcept;
	void stdAlignedDeallocate(Byte* ptr) noexcept;

	using AllocatorDefaultType = natl::Byte;
	template<typename DataType = AllocatorDefaultType>
	struct UntrackedStandardAllocator {
	public:
		using value_type = DataType;
		using reference = DataType&;
		using const_reference = const DataType&;
		using pointer = DataType*;
		using const_pointer = const DataType*;
		using difference_type = PtrDiff;
		using size_type = Size;
		using alloc_result = AllocResult<DataType>;

		template <typename Other>
		using rebind = UntrackedStandardAllocator<Other>;
		using allocator_type = UntrackedStandardAllocator<value_type>;
	private:
		constexpr static Bool testFlag(AllocateFlags lhs, AllocateFlags rhs) noexcept {
			return (lhs & rhs) != AllocateFlags::none;
		}

	public:
		[[nodiscard]] constexpr static alloc_result allocate(const Size number, const AllocateFlags flags = AllocateFlags::none) noexcept {
			alloc_result result{};
			if (testFlag(flags, AllocateFlags::remappable) || testFlag(flags, AllocateFlags::largePages)) {
				return result;
			}
			
			if (isConstantEvaluated()) {
				result.mPtr = std::allocator<DataType>().allocate(static_cast<StdSize>(number));
			} else {
				result.mPtr = reinterpret_cast<pointer>(stdAlignedAllocate(sizeof(DataType) * number, alignof(DataType)));
			}

			if (result.mPtr != nullptr) {
				result.mSize = number;
			}

			if constexpr (isConstantEvaluated() && IsSameC<natl::Byte, Decay<DataType>>) {
				zeroMemory(result);
			} else if (!isConstantEvaluated() && result.mPtr != nullptr && testFlag(flags, AllocateFlags::zeroed)) {
				zeroMemory(reinterpret_cast<natl::Byte*>(result.mPtr), result.mSize * sizeof(DataType));
			}

			return result;
		}
		[[nodiscard]] constexpr static alloc_result allocateAligned(const Size number, const Size alignment, const AllocateFlags flags = AllocateFlags::none) noexcept {
			alloc_result result{};
			if (testFlag(flags, AllocateFlags::remappable) || testFlag(flags, AllocateFlags::largePages)) {
				return result;
			}
			
			if (isConstantEvaluated()) {
				result.mPtr = std::allocator<DataType>().allocate(static_cast<StdSize>(number));
			} else {
				auto maxFunc = [](Size s1, Size s2) -> Size {
					return (s1 > s2) ? s1 : s2;
				};
				result.mPtr = reinterpret_cast<pointer>(stdAlignedAllocate(sizeof(DataType) * number, maxFunc(alignof(DataType), alignment)));
			}

			if (result.mPtr != nullptr) {
				result.mSize = number;
			}

			if constexpr (isConstantEvaluated() && IsSameC<natl::Byte, Decay<DataType>>) {
				zeroMemory(result);
			} else if (!isConstantEvaluated() && result.mPtr != nullptr && testFlag(flags, AllocateFlags::zeroed)) {
				zeroMemory(reinterpret_cast<natl::Byte*>(result.mPtr), result.mSize * sizeof(DataType));
			}

			return result;
		}

		constexpr static Bool deallocate(pointer ptr, const Size number) noexcept {
			if (!ptr) { return false; }
			if (isConstantEvaluated()) {
				std::allocator<DataType>().deallocate(ptr, static_cast<StdSize>(number));
			} else {
				stdAlignedDeallocate(reinterpret_cast<Byte*>(ptr));
			}
			return true;
		}
		static Bool deallocate(pointer ptr) noexcept {
			if (!ptr) { return false; }
			stdAlignedDeallocate(reinterpret_cast<Byte*>(ptr));
			return true;
		}
	};

	namespace impl {
		void standardAllocatorTrack(void* ptr, const Size size) noexcept;
		void standardAllocatorUntrack(void* ptr, const Size size) noexcept;
	}
	Bool isStandardAllocatorTrackingEnabled() noexcept;
	Bool enableStadardAllocatorTracking() noexcept;

	template<typename DataType = AllocatorDefaultType>
	struct StandardAllocator {
	public:
		using support_allocator = UntrackedStandardAllocator<Byte>;
		using typed_support_allocator = UntrackedStandardAllocator<DataType>;

		using value_type = typed_support_allocator::value_type;
		using reference = typed_support_allocator::reference;
		using const_reference = typed_support_allocator::const_reference;
		using pointer = typed_support_allocator::pointer;
		using const_pointer = typed_support_allocator::const_pointer;
		using difference_type = typed_support_allocator::difference_type;
		using size_type = typed_support_allocator::size_type;
		using alloc_result = AllocResult<DataType>;

		template <typename Other>
		using rebind = StandardAllocator<Other>;
		using allocator_type = StandardAllocator<Byte>;
		using typed_allocator_type = StandardAllocator<DataType>;

		constexpr static inline Bool isMeshable = false;

	public:
		[[nodiscard]] constexpr static alloc_result allocate(const Size number, const AllocateFlags flags = AllocateFlags::none) noexcept {
			alloc_result result = typed_support_allocator::allocate(number, flags);
			if (!isConstantEvaluated()) {
				impl::standardAllocatorTrack(reinterpret_cast<void*>(result.mPtr), number * sizeof(value_type));
			}
			return result;
		}
		[[nodiscard]] constexpr static alloc_result allocateAligned(const Size number, const Size alignment, const AllocateFlags flags = AllocateFlags::none) noexcept {
			alloc_result result = typed_support_allocator::allocateAligned(number, alignment, flags);
			if (!isConstantEvaluated()) {
				impl::standardAllocatorTrack(reinterpret_cast<void*>(result.mPtr), number * sizeof(value_type));
			}
			return result;
		}

		constexpr static Bool deallocate(pointer ptr, const Size number) noexcept {
			if (!ptr) { 
				return false; 
			}
			if (!isConstantEvaluated()) {
				impl::standardAllocatorUntrack(reinterpret_cast<void*>(ptr), sizeof(value_type) * number);
			}
			return typed_support_allocator::deallocate(ptr, number);
		}

		static Bool deallocate(pointer ptr) noexcept {
			if (!ptr) {
				return false;
			}
			if (!isConstantEvaluated()) {
				impl::standardAllocatorUntrack(reinterpret_cast<void*>(ptr), 0);
			}
			return typed_support_allocator::deallocate(ptr);
		}
	};

	using DefaultAllocator = StandardAllocator<AllocatorDefaultType>;
	
	template<typename Alloc>
		requires(IsAllocatorC<Alloc>)
	struct AllocatorArg {};
	using DefaultAllocatorArg = AllocatorArg<DefaultAllocator>;

	template<typename DataType, Size MinAlignment, typename Alloc>
		requires(IsAllocatorC<Alloc>)
	struct MinAlignmentAllocator {
	public:
		using support_allocator = Alloc;
		using typed_support_allocator = Alloc::template rebind<DataType>;

		using value_type = typed_support_allocator::value_type;
		using reference = typed_support_allocator::reference;
		using const_reference = typed_support_allocator::const_reference;
		using pointer = typed_support_allocator::pointer;
		using const_pointer = typed_support_allocator::const_pointer;
		using difference_type = typed_support_allocator::difference_type;
		using size_type = typed_support_allocator::size_type;
		using alloc_result = AllocResult<DataType>;

		template <typename Other>
		using rebind = MinAlignmentAllocator<Other, MinAlignment, Alloc>;
		using allocator_type = MinAlignmentAllocator<Byte, MinAlignment, Alloc>;
		using typed_allocator_type = MinAlignmentAllocator<DataType, MinAlignment, Alloc>;

		constexpr static inline Size minAlignment = MinAlignment;

	public:
		[[nodiscard]] constexpr static alloc_result allocate(const Size number, const AllocateFlags flags = AllocateFlags::none) noexcept {
			return typed_support_allocator::allocateAligned(number, minAlignment, flags);
		}
		[[nodiscard]] constexpr static alloc_result allocateAligned(const Size number, const Size alignment, const AllocateFlags flags = AllocateFlags::none) noexcept {
			auto maxFunc = [](Size s1, Size s2) -> Size {
				return (s1 > s2) ? s1 : s2;
			};
			return typed_support_allocator::allocateAligned(number, maxFunc(minAlignment, alignment), flags);
		}

		constexpr static Bool deallocate(pointer ptr, const Size number) noexcept {
			return typed_support_allocator::deallocate(ptr, number);
		}
		static Bool deallocate(pointer ptr) noexcept {
			return typed_support_allocator::deallocate(ptr);
		}
	};

#ifdef NATL_COMPILER_MSVC
#pragma warning(pop)
#endif // NATL_COMPILER_MSVC


	template<typename Type, typename Alloc, typename... ConstructArgs>
	constexpr Type* make(ConstructArgs&&... constructArgs) noexcept {
		Type* ptr = Alloc::template rebind<Type>::allocate(1);
		if (ptr == nullptr) {
			return ptr;
		}
		construct<Type, ConstructArgs...>(ptr, forward<ConstructArgs>(constructArgs)...);
		return ptr;
	}

	template<typename Type, typename Alloc>
	constexpr void destory(Type* ptr) noexcept {
		if (ptr == nullptr) {
			return;
		}

		deconstruct<Type>(ptr);
		Alloc::deallocate(ptr, 1);
	}
}