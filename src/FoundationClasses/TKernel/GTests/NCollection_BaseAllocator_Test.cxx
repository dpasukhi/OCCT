// Copyright (c) 2025 OPEN CASCADE SAS
//
// This file is part of Open CASCADE Technology software library.
//
// This library is free software; you can redistribute it and/or modify it under
// the terms of the GNU Lesser General Public License version 2.1 as published
// by the Free Software Foundation, with special exception defined in the file
// OCCT_LGPL_EXCEPTION.txt. Consult the file LICENSE_LGPL_21.txt included in OCCT
// distribution for complete text of the license and disclaimer of any warranty.
//
// Alternatively, this file may be used under the terms of Open CASCADE
// commercial license or contractual agreement.

#include <NCollection_BaseAllocator.hxx>
#include <NCollection_DataMap.hxx>
#include <NCollection_DoubleMap.hxx>
#include <NCollection_DynamicArray.hxx>
#include <NCollection_IncAllocator.hxx>
#include <NCollection_IndexedDataMap.hxx>
#include <NCollection_IndexedMap.hxx>
#include <NCollection_Map.hxx>
#include <NCollection_OrderedMap.hxx>

#include <gtest/gtest.h>

// Simple struct to test allocations
struct TestStruct
{
  int    myValue1;
  double myValue2;
  char   myChar;

  TestStruct(int theVal1 = 0, double theVal2 = 0.0, char theChar = 'A')
      : myValue1(theVal1),
        myValue2(theVal2),
        myChar(theChar)
  {
  }

  bool operator==(const TestStruct& other) const
  {
    return myValue1 == other.myValue1 && fabs(myValue2 - other.myValue2) < 1e-10
           && myChar == other.myChar;
  }
};

TEST(NCollection_BaseAllocatorTest, DefaultInstance)
{
  // Get default allocator
  occ::handle<NCollection_BaseAllocator> aDefaultAlloc =
    NCollection_BaseAllocator::CommonBaseAllocator();

  // Ensure it's not null
  EXPECT_FALSE(aDefaultAlloc.IsNull());

  // Test that we get the same instance when requesting default allocator again
  occ::handle<NCollection_BaseAllocator> anotherDefaultAlloc =
    NCollection_BaseAllocator::CommonBaseAllocator();
  EXPECT_EQ(aDefaultAlloc, anotherDefaultAlloc);
}

TEST(NCollection_BaseAllocatorTest, Allocate)
{
  occ::handle<NCollection_BaseAllocator> anAlloc = NCollection_BaseAllocator::CommonBaseAllocator();

  // Test allocation of different sizes
  void* ptr1 = anAlloc->Allocate(10);
  EXPECT_NE(ptr1, nullptr);

  void* ptr2 = anAlloc->Allocate(100);
  EXPECT_NE(ptr2, nullptr);

  void* ptr3 = anAlloc->Allocate(1000);
  EXPECT_NE(ptr3, nullptr);

  // Allocations should return different pointers
  EXPECT_NE(ptr1, ptr2);
  EXPECT_NE(ptr1, ptr3);
  EXPECT_NE(ptr2, ptr3);

  // Free the allocated memory
  anAlloc->Free(ptr1);
  anAlloc->Free(ptr2);
  anAlloc->Free(ptr3);
}

TEST(NCollection_BaseAllocatorTest, AllocateStruct)
{
  occ::handle<NCollection_BaseAllocator> anAlloc = NCollection_BaseAllocator::CommonBaseAllocator();

  // Allocate and construct test struct
  TestStruct* pStruct = static_cast<TestStruct*>(anAlloc->Allocate(sizeof(TestStruct)));
  EXPECT_NE(pStruct, nullptr);

  // Use placement new to construct object at allocated memory
  new (pStruct) TestStruct(42, 3.14159, 'Z');

  // Verify object values
  EXPECT_EQ(pStruct->myValue1, 42);
  EXPECT_DOUBLE_EQ(pStruct->myValue2, 3.14159);
  EXPECT_EQ(pStruct->myChar, 'Z');

  // Destruct the object and free memory
  pStruct->~TestStruct();
  anAlloc->Free(pStruct);
}

TEST(NCollection_BaseAllocatorTest, AllocateArray)
{
  occ::handle<NCollection_BaseAllocator> anAlloc = NCollection_BaseAllocator::CommonBaseAllocator();

  const int arraySize = 5;

  // Allocate memory for an array of test structs
  TestStruct* pArray = static_cast<TestStruct*>(anAlloc->Allocate(arraySize * sizeof(TestStruct)));
  EXPECT_NE(pArray, nullptr);

  // Construct objects at allocated memory
  for (int i = 0; i < arraySize; ++i)
  {
    new (&pArray[i]) TestStruct(i, i * 1.5, static_cast<char>('A' + i));
  }

  // Verify object values
  for (int i = 0; i < arraySize; ++i)
  {
    EXPECT_EQ(pArray[i].myValue1, i);
    EXPECT_DOUBLE_EQ(pArray[i].myValue2, i * 1.5);
    EXPECT_EQ(pArray[i].myChar, static_cast<char>('A' + i));
  }

  // Destruct objects and free memory
  for (int i = 0; i < arraySize; ++i)
  {
    pArray[i].~TestStruct();
  }
  anAlloc->Free(pArray);
}

TEST(NCollection_BaseAllocatorTest, UsageWithVector)
{
  // Create a collection using the default allocator
  NCollection_DynamicArray<TestStruct> aVector;

  // Add elements
  aVector.Append(TestStruct(10, 1.0, 'X'));
  aVector.Append(TestStruct(20, 2.0, 'Y'));
  aVector.Append(TestStruct(30, 3.0, 'Z'));

  // Verify elements were stored correctly
  EXPECT_EQ(aVector.Length(), 3);
  EXPECT_EQ(aVector(0).myValue1, 10);
  EXPECT_DOUBLE_EQ(aVector(0).myValue2, 1.0);
  EXPECT_EQ(aVector(0).myChar, 'X');

  EXPECT_EQ(aVector(1).myValue1, 20);
  EXPECT_DOUBLE_EQ(aVector(1).myValue2, 2.0);
  EXPECT_EQ(aVector(1).myChar, 'Y');

  EXPECT_EQ(aVector(2).myValue1, 30);
  EXPECT_DOUBLE_EQ(aVector(2).myValue2, 3.0);
  EXPECT_EQ(aVector(2).myChar, 'Z');

  // Create a custom allocator
  occ::handle<NCollection_BaseAllocator> aCustomAlloc =
    NCollection_BaseAllocator::CommonBaseAllocator();

  // Create a collection using custom allocator
  NCollection_DynamicArray<TestStruct> aVectorWithCustomAlloc(5, aCustomAlloc);

  // Add elements
  aVectorWithCustomAlloc.Append(TestStruct(40, 4.0, 'P'));
  aVectorWithCustomAlloc.Append(TestStruct(50, 5.0, 'Q'));

  // Verify elements were stored correctly
  EXPECT_EQ(aVectorWithCustomAlloc.Length(), 2);
  EXPECT_EQ(aVectorWithCustomAlloc(0).myValue1, 40);
  EXPECT_DOUBLE_EQ(aVectorWithCustomAlloc(0).myValue2, 4.0);
  EXPECT_EQ(aVectorWithCustomAlloc(0).myChar, 'P');

  EXPECT_EQ(aVectorWithCustomAlloc(1).myValue1, 50);
  EXPECT_DOUBLE_EQ(aVectorWithCustomAlloc(1).myValue2, 5.0);
  EXPECT_EQ(aVectorWithCustomAlloc(1).myChar, 'Q');
}

TEST(NCollection_BaseAllocatorTest, CopyAndMove)
{
  occ::handle<NCollection_BaseAllocator> anAlloc1 =
    NCollection_BaseAllocator::CommonBaseAllocator();

  // Create a collection with allocator
  NCollection_DynamicArray<TestStruct> aVector1(5, anAlloc1);
  aVector1.Append(TestStruct(10, 1.0, 'A'));
  aVector1.Append(TestStruct(20, 2.0, 'B'));

  // Copy constructor should preserve the allocator
  NCollection_DynamicArray<TestStruct> aVector2(aVector1);
  EXPECT_EQ(aVector2.Length(), 2);
  EXPECT_EQ(aVector2(0), TestStruct(10, 1.0, 'A'));
  EXPECT_EQ(aVector2(1), TestStruct(20, 2.0, 'B'));

  // Create a new collection with new allocator
  occ::handle<NCollection_BaseAllocator> anAlloc2 =
    NCollection_BaseAllocator::CommonBaseAllocator();
  NCollection_DynamicArray<TestStruct> aVector3(5, anAlloc2);

  // Assignment operator should preserve the destination's allocator
  aVector3 = aVector1;
  EXPECT_EQ(aVector3.Length(), 2);
  EXPECT_EQ(aVector3(0), TestStruct(10, 1.0, 'A'));
  EXPECT_EQ(aVector3(1), TestStruct(20, 2.0, 'B'));
}

TEST(NCollection_BaseAllocatorTest, BigAllocation)
{
  occ::handle<NCollection_BaseAllocator> anAlloc = NCollection_BaseAllocator::CommonBaseAllocator();

  // Test a large allocation
  const size_t largeSize = 1024 * 1024; // 1MB
  void*        pLarge    = anAlloc->Allocate(largeSize);
  EXPECT_NE(pLarge, nullptr);

  // Write to the allocated memory to verify it's usable
  memset(pLarge, 0xAB, largeSize);

  // Free the allocated memory
  anAlloc->Free(pLarge);
}

namespace
{
//! Allocator that counts requests of a container.
struct CountingAllocator : public NCollection_BaseAllocator
{
  void* Allocate(const size_t theSize) override;
  void* AllocateOptimal(const size_t theSize) override;
  void  Free(void* theAddress) override;

  size_t NbBytes = 0; //!< Requested bytes
  size_t NbFrees = 0; //!< Released allocations
};

//==================================================================================================

void* CountingAllocator::Allocate(const size_t theSize)
{
  NbBytes += theSize;
  return NCollection_BaseAllocator::Allocate(theSize);
}

//==================================================================================================

void* CountingAllocator::AllocateOptimal(const size_t theSize)
{
  NbBytes += theSize;
  return NCollection_BaseAllocator::AllocateOptimal(theSize);
}

//==================================================================================================

void CountingAllocator::Free(void* theAddress)
{
  NbFrees += theAddress != nullptr ? 1 : 0;
  NCollection_BaseAllocator::Free(theAddress);
}

//==================================================================================================

//! Adds keys to a map and checks that it returns no memory and takes same amount
//! for each half of keys. An allocator without reuse of freed memory,
//! like NCollection_IncAllocator, loses no bytes then.
template <class TheMap, class TheAdd>
void checkGrowth(const TheAdd& theAdd)
{
  const int                      THE_NB_KEYS = 5000;
  occ::handle<CountingAllocator> anAlloc     = new CountingAllocator();
  TheMap                         aMap(1, anAlloc);
  for (int i = 1; i <= THE_NB_KEYS; ++i)
  {
    theAdd(aMap, i);
  }
  const size_t aFirstHalf = anAlloc->NbBytes;
  for (int i = THE_NB_KEYS + 1; i <= 2 * THE_NB_KEYS; ++i)
  {
    theAdd(aMap, i);
  }
  const size_t aSecondHalf = anAlloc->NbBytes - aFirstHalf;

  EXPECT_EQ(anAlloc->NbFrees, 0u);
  // Last block of nodes may be partly unused, a block is 2 KB at most.
  EXPECT_LE(aFirstHalf, aSecondHalf + 2048);
  EXPECT_LE(aSecondHalf, aFirstHalf + 2048);
}
} // namespace

TEST(NCollection_BaseAllocatorTest, MapGrowth_CustomAllocator_TakesNodeMemoryOnly)
{
  checkGrowth<NCollection_Map<int>>(
    [](NCollection_Map<int>& theMap, const int theKey) { theMap.Add(theKey); });
  checkGrowth<NCollection_DataMap<int, int>>(
    [](NCollection_DataMap<int, int>& theMap, const int theKey) { theMap.Bind(theKey, theKey); });
  checkGrowth<NCollection_OrderedMap<int>>(
    [](NCollection_OrderedMap<int>& theMap, const int theKey) { theMap.Add(theKey); });
  checkGrowth<NCollection_DoubleMap<int, int>>(
    [](NCollection_DoubleMap<int, int>& theMap, const int theKey) { theMap.Bind(theKey, theKey); });
  checkGrowth<NCollection_IndexedMap<int>>(
    [](NCollection_IndexedMap<int>& theMap, const int theKey) { theMap.Add(theKey); });
  checkGrowth<NCollection_IndexedDataMap<int, int>>(
    [](NCollection_IndexedDataMap<int, int>& theMap, const int theKey) {
      theMap.Add(theKey, theKey);
    });
}

TEST(NCollection_BaseAllocatorTest, MapRemoveAndAdd_CustomAllocator_ReusesNodeMemory)
{
  occ::handle<CountingAllocator> anAlloc = new CountingAllocator();
  NCollection_Map<int>           aMap(1, anAlloc);
  NCollection_IndexedMap<int>    anIndexedMap(1, anAlloc);
  for (int i = 1; i <= 1000; ++i)
  {
    aMap.Add(i);
    anIndexedMap.Add(i);
  }
  const size_t aNbBytes = anAlloc->NbBytes;

  for (int i = 1; i <= 10000; ++i)
  {
    aMap.Remove(i);
    aMap.Add(1000 + i);
    anIndexedMap.RemoveKey(i);
    anIndexedMap.Add(1000 + i);
  }

  EXPECT_EQ(anAlloc->NbBytes, aNbBytes);
  EXPECT_EQ(aMap.Extent(), 1000);
  EXPECT_EQ(anIndexedMap.Extent(), 1000);
}

TEST(NCollection_BaseAllocatorTest, MapClearAndReset_IncAllocator_ReusesSameMemory)
{
  occ::handle<NCollection_IncAllocator> anAlloc = new NCollection_IncAllocator();
  NCollection_Map<int>                  aMap(1, anAlloc);
  NCollection_DataMap<int, int>         aDataMap(1, anAlloc);
  NCollection_IndexedMap<int>           anIndexedMap(1, anAlloc);
  void*                                 aFirstEnd = nullptr;
  for (int aPass = 0; aPass < 5; ++aPass)
  {
    for (int i = 1; i <= 2000; ++i)
    {
      aMap.Add(i);
      aDataMap.Bind(i, i);
      anIndexedMap.Add(i);
    }
    // Same address after same requests shows that no allocator memory stays taken.
    // First pass is skipped, allocator orders its blocks on first reset.
    void* anEnd = anAlloc->Allocate(8);
    if (aPass == 1)
    {
      aFirstEnd = anEnd;
    }
    if (aPass >= 1)
    {
      EXPECT_EQ(anEnd, aFirstEnd) << "pass " << aPass;
    }

    aMap.Clear();
    aDataMap.Clear();
    anIndexedMap.Clear();
    anAlloc->Reset(false);
  }
}

TEST(NCollection_BaseAllocatorTest, MapNode_SmallKeyAndIndex_TakeOnePointerPair)
{
  // Node of an indexed map of int is chain link, key and index.
  occ::handle<CountingAllocator> anAlloc = new CountingAllocator();
  NCollection_IndexedMap<int>    anIndexedMap(1, anAlloc);
  NCollection_DataMap<int, int>  aDataMap(1, anAlloc);
  anIndexedMap.Add(1);
  anIndexedMap.Add(2);
  EXPECT_EQ(anAlloc->NbBytes, 2 * (sizeof(void*) + 2 * sizeof(int)));

  const size_t aNbBytes = anAlloc->NbBytes;
  aDataMap.Bind(1, 1);
  aDataMap.Bind(2, 2);
  // Block of a node map also has a header of 16 bytes at most.
  EXPECT_LE(anAlloc->NbBytes - aNbBytes, 16 + 2 * (sizeof(void*) + 2 * sizeof(int)));
}
