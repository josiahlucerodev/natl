#pragma once 

//@begin_non_modules
//std
#include <initializer_list>
//@end_non_modules

//own
#include "../util/dataMovement.h"
#include "../util/allocator.h"
#include "../util/algorithm.h"
#include "../util/typePack.h"
#include "../util/typeTraits.h"
#include "../util/iterators.h"
#include "../util/option.h"
#include "../container/arrayView.h"

//@export
namespace natl {
	template<typename DataType, Size Number>
	struct Array {
	public:
		using value_type = DataType;
		using reference = DataType&;
		using const_reference = const DataType&;
		using pointer = DataType*;
		using const_pointer = const DataType*;
		using optional_pointer = Option<DataType*>;
		using optional_const_pointer = Option<const DataType*>;
		using difference_type = PtrDiff;
		using size_type = Size;

		using iterator = ContiguousIterator<DataType>;
		using const_iterator = ConstContiguousIterator<DataType>;
		using reverse_iterator = ReverseContiguousIterator<DataType>;
		using const_reverse_iterator = ReverseConstContiguousIterator<DataType>;

		constexpr static natl::Size number = Number;
		constexpr static natl::Size staticSize = Number;
	public:	
		DataType dataStorage[Number];

	public:
		constexpr Array() = default;
		constexpr Array(const Array&) noexcept = default;
		constexpr Array(Array&&) noexcept = default;
		constexpr Array(std::initializer_list<DataType> ilist) noexcept {
			uninitializedCopyCountNoOverlap<const_pointer, pointer>(ilist.begin(), beginPtr(), min<Size>(ilist.size(), size()));
		};

		//destructor
		constexpr ~Array() = default;

		//util
		constexpr Array& self() noexcept { return *this; }
		constexpr const Array& self() const noexcept { return *this; }

		//assignment 
		constexpr Array& operator=(const Array&) noexcept = default;
		constexpr Array& operator=(Array&&) noexcept = default;
		constexpr Array& operator=(std::initializer_list<DataType> ilist) noexcept {
			copyCountNoOverlap<const_pointer, pointer>(ilist.begin(), data(), min<Size>(ilist.size(), size()));
			return self();
		}

		//element access
		constexpr reference at(const size_type index) noexcept { return data()[index]; };
		constexpr const_reference at(const size_type index) const noexcept { return data()[index]; };

		constexpr reference operator[](const size_type index) noexcept { return data()[index]; }
		constexpr const_reference operator[](const size_type index) const noexcept { return data()[index]; }

		constexpr size_type frontIndex() const noexcept { return 0; }
		constexpr size_type backIndex() const noexcept { return Number ? Number - 1 : 0; }

		constexpr reference front() noexcept { return at(frontIndex()); }
		constexpr const_reference front() const noexcept { return at(frontIndex()); }

		constexpr reference back() noexcept { return at(backIndex()); }
		constexpr const_reference back() const noexcept { return at(backIndex()); }

		constexpr pointer data() noexcept { 
			return dataStorage; 
		}
		constexpr const_pointer data() const noexcept { 
			return dataStorage;
		};

		constexpr operator ArrayView<value_type>() noexcept {
			return ArrayView<value_type>(data(), size());
		}
		constexpr operator ArrayView<const value_type>() const noexcept {
			return ArrayView<const value_type>(data(), size());
		}

		constexpr ArrayView<value_type> toArrayView() noexcept {
			return ArrayView<value_type>(data(), size());
		}
		constexpr ArrayView<const value_type> toArrayView() const noexcept {
			return ArrayView<const value_type>(data(), size());
		}

		//iterators
		constexpr pointer beginPtr() noexcept { return data(); }
		constexpr const_pointer beginPtr() const noexcept { return data(); }
		constexpr pointer endPtr() noexcept { return data() + Number; }
		constexpr const_pointer endPtr() const noexcept { return data() + Number; }

		constexpr iterator begin() noexcept { return iterator(beginPtr(), beginPtr(), endPtr()); }
		constexpr const_iterator begin() const noexcept { return const_iterator(beginPtr(), beginPtr(), endPtr()); }
		constexpr const_iterator cbegin() const noexcept { return const_iterator(beginPtr(), beginPtr(), endPtr()); }
		constexpr iterator end() noexcept { return iterator(endPtr(), beginPtr(), endPtr()); }
		constexpr const_iterator end() const noexcept { return const_iterator(endPtr(), beginPtr(), endPtr()); }
		constexpr const_iterator cend() const noexcept { return const_iterator(endPtr(), beginPtr(), endPtr()); }
		constexpr reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
		constexpr const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
		constexpr const_reverse_iterator crbegin() const noexcept { return const_reverse_iterator(end()); }
		constexpr reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
		constexpr const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
		constexpr const_reverse_iterator crend() const noexcept { return const_reverse_iterator(begin()); }

		//capacity
		constexpr Bool isEmpty() const noexcept { return !Bool(Number); }
		constexpr Bool isNotEmpty() const noexcept { return !isEmpty(); }
		constexpr operator Bool() const noexcept { return isNotEmpty(); }

		consteval static Size size() noexcept { return Number; }
		consteval static size_type max_size() noexcept { return size(); }

		//operations
		constexpr void fill(const DataType& value) noexcept {
			fillCount<pointer, DataType>(data(), value, size());
		}
		constexpr void swap(Array& other) noexcept {
			natl::swap<Array>(self(), other);
		}
	};

	template<typename DataType, Size Number>
	struct IsTriviallyCompareableV<Array<DataType, Number>>
		: IsTriviallyCompareableV<DataType> {};

	template<typename DataType, Size Number>
	struct IsTriviallyRelocatableV<Array<DataType, Number>>
		: IsTriviallyRelocatableV<DataType> {};
	template<typename DataType, Size Number>
	struct IsTriviallyConstructibleV<Array<DataType, Number>>
		: IsTriviallyConstructibleV<DataType> {};
	template<typename DataType, Size Number>
	struct IsTriviallyDestructibleV<Array<DataType, Number>>
		: IsTriviallyDestructibleV<DataType> {};

	template<typename DataType, Size Number>
	struct IsTriviallyConstRefConstructibleV<Array<DataType, Number>>
		: IsTriviallyConstRefConstructibleV<DataType> {};
	template<typename DataType, Size Number>
	struct IsTriviallyMoveConstructibleV<Array<DataType, Number>>
		: IsTriviallyMoveConstructibleV<DataType> {};

	template<typename DataType, Size Number>
	struct IsTriviallyConstRefAssignableV<Array<DataType, Number>>
		: IsTriviallyConstRefAssignableV<DataType> {};
	template<typename DataType, Size Number>
	struct IsTriviallyMoveAssignableV<Array<DataType, Number>>
		: IsTriviallyMoveAssignableV<DataType> {};

	template<typename DataType, Size... Dimensions>
	struct MDArray {
		using value_type = DataType;
		using reference = DataType&;
		using const_reference = const DataType&;
		using pointer = DataType*;
		using const_pointer = const DataType*;
		using optional_pointer = Option<DataType*>;
		using optional_const_pointer = Option<const DataType*>;
		using difference_type = PtrDiff;
		using size_type = Size;
	private:
		using BaseArray = Array<DataType, multiplySizes(Dimensions...)>;
		BaseArray dataArray;
	public:
		//constructor
		constexpr MDArray() noexcept = default;
		constexpr MDArray(const MDArray&) noexcept = default;
		constexpr MDArray(MDArray&&) noexcept = default;
		constexpr MDArray(std::initializer_list<DataType> ilist) noexcept requires(IsConst<DataType>) : dataArray(ilist) {};
	
		//util
		constexpr MDArray& self() noexcept { return *this; }
		constexpr const MDArray& self() const noexcept { return *this; }

		constexpr BaseArray& asArray() noexcept { return dataArray; }
		constexpr const BaseArray& asArray() const noexcept { dataArray; }

		//assignment 
		constexpr MDArray& operator=(const MDArray&) noexcept = default;
		constexpr MDArray& operator=(MDArray&&) noexcept = default;
		constexpr MDArray& operator=(std::initializer_list<DataType> ilist) noexcept {
			asArray() = ilist;
			return self();
		}

	public:
		//index calculation
		constexpr Size calculateLinearIndex(AlwaysType<Dimensions, Size>... indexesArgs) const noexcept {
			constexpr Size dimensions[] = { Dimensions... };
			Size indexes[] = { indexesArgs... };

			Size index = 0;
			Size mul = 1;

			for (Size i = 0; i != sizeof...(Dimensions); ++i) {
				index += indexes[i] * mul;
				mul *= dimensions[i];
			}
			return index;
		}
		constexpr Size calculateLinearIndexBounded(AlwaysType<Dimensions, Size>... indexesArgs) const noexcept {
			constexpr Size dimensions[] = { Dimensions... };
			const Size indexes[] = { indexesArgs... };
			Size index = 0;
			Size mul = 1;

			for (Size i = 0; i != sizeof...(Dimensions); ++i) {
				index += min<Size>(indexes[i], dimensions[i] - 1) * mul;
				mul *= dimensions[i];
			}
			return index;
		}

		//element access
		constexpr reference at(AlwaysType<Dimensions, Size>... indices) noexcept { return data()[calculateLinearIndex(indices...)]; }
		constexpr const_reference at(AlwaysType<Dimensions, Size>... indices) const noexcept { return data()[calculateLinearIndex(indices...)]; }

		constexpr reference atBounded(AlwaysType<Dimensions, Size>... indices) noexcept { return data()[calculateLinearIndexBounded(indices...)]; }
		constexpr const_reference atBounded(AlwaysType<Dimensions, Size>... indices) const noexcept { return data()[calculateLinearIndexBounded(indices...)]; }

		constexpr pointer data() noexcept { return asArray().data(); }
		constexpr const_pointer data() const noexcept {  return asArray().data(); };

		//capacity 
		constexpr Bool isEmpty() const noexcept { return !Bool(BaseArray::size()); }
		constexpr Bool isNotEmpty() const noexcept { return !isEmpty(); }
		constexpr operator Bool() const noexcept { return isNotEmpty(); }

		consteval static Size numberOfDimension() noexcept {
			return sizeof...(Dimensions);
		}
		template<Size dimensionIndex>
		consteval static Size dimensionSize() noexcept {
			static_assert(dimensionIndex < numberOfDimension(), "natl: MDArray dimensionSize() call | error: dimensionIndex >= numberOfDimension");
			constexpr Size dimensions[] = { Dimensions... };
			return dimensions[dimensionIndex];
		}
		consteval static Size size() noexcept {
			return BaseArray::size();
		}

		//operations
		constexpr void fill(const DataType& value) noexcept {
			asArray().fill(value);
		}
		constexpr void swap(MDArray& other) noexcept {
			asArray().swap(asArray(), other);
		}
	};

	template<typename DataType, Size... Dimensions>
	struct IsTriviallyCompareableV<MDArray<DataType, Dimensions...>>
		: IsTriviallyCompareableV<DataType> {};

	template<typename DataType, Size... Dimensions>
	struct IsTriviallyRelocatableV<MDArray<DataType, Dimensions...>>
		: IsTriviallyRelocatableV<DataType> {};
	template<typename DataType, Size... Dimensions>
	struct IsTriviallyConstructibleV<MDArray<DataType, Dimensions...>>
		: IsTriviallyConstructibleV<DataType> {};
	template<typename DataType, Size... Dimensions>
	struct IsTriviallyDestructibleV<MDArray<DataType, Dimensions...>>
		: IsTriviallyDestructibleV<DataType> {};

	template<typename DataType, Size... Dimensions>
	struct IsTriviallyConstRefConstructibleV<MDArray<DataType, Dimensions...>>
		: IsTriviallyConstRefConstructibleV<DataType> {};
	template<typename DataType, Size... Dimensions>
	struct IsTriviallyMoveConstructibleV<MDArray<DataType, Dimensions...>>
		: IsTriviallyMoveConstructibleV<DataType> {};

	template<typename DataType, Size... Dimensions>
	struct IsTriviallyConstRefAssignableV<MDArray<DataType, Dimensions...>>
		: IsTriviallyConstRefAssignableV<DataType> {};
	template<typename DataType, Size... Dimensions>
	struct IsTriviallyMoveAssignableV<MDArray<DataType, Dimensions...>>
		: IsTriviallyMoveAssignableV<DataType> {};
}