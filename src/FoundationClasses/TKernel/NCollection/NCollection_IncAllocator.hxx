// Copyright (c) 2002-2023 OPEN CASCADE SAS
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

#ifndef NCollection_IncAllocator_HeaderFile
#define NCollection_IncAllocator_HeaderFile

#include <NCollection_BaseAllocator.hxx>
#include <NCollection_OccAllocator.hxx>
#include <NCollection_Allocator.hxx>
#include <Standard_MemoryUtils.hxx>

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>

//! Incremental memory allocator. Memory is cut from large blocks by moving a pointer,
//! so an allocation costs a few instructions and has no header of its own.
//! Free() does nothing. Memory returns to system only on Reset(true) or destruction.
//!
//! Use it for many small objects with one common lifetime, for example nodes of maps
//! and lists of one algorithm. Do not use it where objects are freed and allocated
//! again many times, because freed memory is not reused before Reset().
//!
//! Reset(false) keeps blocks. Next allocations take them again in order of first use,
//! so a repeated sequence of requests needs no new memory.
//!
//! Thread safety is off by default, see SetThreadSafe(). In that mode threads cut memory
//! from current block without a lock, and only a change of block takes a mutex.
//! An allocator per thread is still faster.
//!
//! @code
//! occ::handle<NCollection_IncAllocator> anAlloc = new NCollection_IncAllocator();
//! for (const TopoDS_Shape& aFace : aFaces)
//! {
//!   NCollection_Map<TopoDS_Shape> aMap(1, anAlloc);
//!   // fill and use aMap
//!   aMap.Clear();
//!   anAlloc->Reset(false);
//! }
//! @endcode
class NCollection_IncAllocator : public NCollection_BaseAllocator
{
public:
  //! Creates an allocator with thread safety disabled.
  //! @param[in] theBlockSize data bytes of first blocks. Values below THE_MINIMUM_BLOCK_SIZE
  //!            select THE_MINIMUM_BLOCK_SIZE. Later blocks grow step by step.
  Standard_EXPORT NCollection_IncAllocator(const size_t theBlockSize = THE_MINIMUM_BLOCK_SIZE);

  //! Allows or forbids calls of Allocate() from several threads at once.
  //! Reset() must never run together with another call.
  //! @warning Must not be called while another thread uses this allocator.
  Standard_EXPORT void SetThreadSafe(const bool theIsThreadSafe = true);

  //! Allocates storage aligned to alignof(std::max_align_t).
  //! @param[in] theSize number of bytes to allocate
  //! @return aligned storage. A zero-byte request consumes no space in block.
  //! @throws Standard_OutOfMemory if allocation fails or its size cannot be represented
  void* Allocate(const size_t theSize) override { return AllocateOptimal(theSize); }

  //! Same as Allocate().
  Standard_EXPORT void* AllocateOptimal(const size_t theSize) override;

  //! Does nothing. Memory is reused only after Reset().
  void Free(void*) override {}

  //! Releases all blocks.
  Standard_EXPORT ~NCollection_IncAllocator() override;

  //! Makes all memory available again.
  //! @warning All storage allocated before becomes invalid. Destructors are not called.
  //! @param[in] theReleaseMemory if true, blocks return to system,
  //!            otherwise they are kept for next allocations
  Standard_EXPORT void Reset(const bool theReleaseMemory = false);

private:
  NCollection_IncAllocator(const NCollection_IncAllocator&)            = delete;
  NCollection_IncAllocator& operator=(const NCollection_IncAllocator&) = delete;

  //! Header of a memory block. Data bytes follow it.
  struct alignas(std::max_align_t) Block
  {
    Block*              Next; //!< Next block of same list
    size_t              Size; //!< Number of data bytes
    std::atomic<size_t> Used; //!< Number of data bytes given out

    //! Returns address of data byte with given offset.
    char* Data(const size_t theOffset) noexcept
    {
      return reinterpret_cast<char*>(this) + sizeof(Block) + theOffset;
    }
  };

  //! Takes a kept or new block for a request that does not fit into current block.
  void* allocateSlow(const size_t theSize);

  //! Returns all blocks to system.
  void clean() noexcept;

public:
  static constexpr size_t THE_DEFAULT_BLOCK_SIZE = 1024 * 12;

  static constexpr size_t THE_MINIMUM_BLOCK_SIZE = 1024 * 2;

private:
  std::atomic<Block*>         myCurrent{nullptr}; //!< Block that serves requests
  Block*                      myUsed = nullptr;   //!< Blocks in use, last taken first
  Block*                      myFree = nullptr;   //!< Blocks kept by Reset(), in order of reuse
  size_t                      myBlockSize;        //!< Data bytes of next new block
  size_t                      myFirstBlockSize;   //!< Value of myBlockSize after Reset(true)
  unsigned int                myBlockCount = 0;   //!< Number of blocks with regular size
  std::unique_ptr<std::mutex> myMutex;            //!< Lock of block change, null if not used

public:
  DEFINE_STANDARD_RTTIEXT(NCollection_IncAllocator, NCollection_BaseAllocator)
};

#endif
