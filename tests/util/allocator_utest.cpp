//@file_not_module

//@begin_non_modules
//natl
#include <natl/util/testMacros.h>
//@end_non_modules

//natl
#include <natl/util/test.h>
#include <natl/util/allocator.h>

struct AllocatorTestSuite : public natl::TestSuite<AllocatorTestSuite> {};

template<typename test_suite_type = AllocatorTestSuite>
struct AllocatorTestSuiteTests {
	constexpr static void standardAllocTest(test_suite_type& ts) noexcept {
		using alloc = natl::StandardAllocator<>;
		natl::ByteAllocResult allocResult{};

		allocResult = alloc::allocate(1);
		ts.assertNotNull(allocResult.mPtr);
		ts.assertEqual(1, allocResult.mSize);
		ts.assertTrue(alloc::deallocate(allocResult.mPtr, allocResult.mSize));

		allocResult = alloc::allocate(1, natl::AllocateFlags::largePages);
		ts.assertNull(allocResult.mPtr);
		ts.assertEqual(0, allocResult.mSize);
		
		allocResult = alloc::allocate(1, natl::AllocateFlags::remappable);
		ts.assertNull(allocResult.mPtr);
		ts.assertEqual(0, allocResult.mSize);

		allocResult = alloc::allocate(1, natl::AllocateFlags::zeroed);
		ts.assertNotNull(allocResult.mPtr);
		ts.assertEqual(1, allocResult.mSize);
		ts.assertEqual(natl::Byte(0), *allocResult.mPtr);
		ts.assertTrue(alloc::deallocate(allocResult.mPtr, allocResult.mSize));
	}
	NATL_REGISTER_TEST_CONSTEXPR(standardAllocTest);
};

NATL_REGISTER_STD_TESTS(AllocatorTestSuite);

NATL_TESTS_MAIN();