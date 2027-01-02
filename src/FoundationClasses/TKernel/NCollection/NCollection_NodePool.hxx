// Created on: 2026-08-07
// Copyright (c) 2026 OPEN CASCADE SAS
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

#ifndef NCollection_NodePool_HeaderFile
#define NCollection_NodePool_HeaderFile

#include <NCollection_BaseAllocator.hxx>
#include <Standard.hxx>
#include <Standard_DefineAlloc.hxx>

#include <cstddef>
#include <cstdint>
#include <utility>

//! Storage of equal-size nodes of one container, taken from its allocator in blocks.
//!
//! A node taken from a block has no allocation header, and all nodes are released block by block.
//! A freed node is kept in a list and handed out again by next Allocate().
//! Memory returns to allocator only on Release().
//! Pool does not construct or destroy nodes and does not keep allocator.
//! Owner passes same allocator to each call and calls Release() before destruction.
//! A node must be at least one pointer large.
//! @code
//!   NCollection_NodePool aPool;
//!   void* aNode = aPool.Allocate(sizeof(MyNode));
//!   if (aNode == nullptr)
//!   {
//!     aNode = aPool.AllocateInNewBlock(sizeof(MyNode), aNbNodesInContainer / 2, anAllocator);
//!   }
//!   ...
//!   aPool.Free(aNode);
//!   ...
//!   aPool.Release(anAllocator);
//! @endcode
class NCollection_NodePool
{
public:
  DEFINE_STANDARD_ALLOC

  //! Creates an empty pool without allocation.
  NCollection_NodePool() noexcept = default;

  //! Takes blocks and kept nodes of another pool.
  NCollection_NodePool(NCollection_NodePool&& theOther) noexcept
      : myBlocks(theOther.myBlocks),
        myFreeNodes(theOther.myFreeNodes)
  {
    theOther.myBlocks    = nullptr;
    theOther.myFreeNodes = nullptr;
  }

  NCollection_NodePool(const NCollection_NodePool&)            = delete;
  NCollection_NodePool& operator=(const NCollection_NodePool&) = delete;
  NCollection_NodePool& operator=(NCollection_NodePool&&)      = delete;

  //! Destructor. Owner calls Release() before.
  ~NCollection_NodePool() = default;

  //! Returns storage of a kept node or next free place of newest block.
  //! @param[in] theNodeSize size of node in bytes, same in all calls for one pool
  //! @return storage, or null if a new block is needed
  void* Allocate(const size_t theNodeSize) noexcept
  {
    if (myFreeNodes != nullptr)
    {
      void* aNode = myFreeNodes;
      myFreeNodes = *static_cast<void**>(aNode);
      return aNode;
    }
    if (myBlocks != nullptr && myBlocks->Used < myBlocks->Capacity)
    {
      return reinterpret_cast<char*>(myBlocks + 1) + theNodeSize * (myBlocks->Used++);
    }
    return nullptr;
  }

  //! Allocates a new block and returns its first node.
  //! @param[in] theNodeSize  size of node, bytes
  //! @param[in] theNbNodes   wanted number of nodes in block, limited to 2 nodes .. about 2 KB
  //! @param[in] theAllocator allocator of owner
  //! @return storage of first node of new block
  Standard_EXPORT void* AllocateInNewBlock(
    const size_t                                  theNodeSize,
    const size_t                                  theNbNodes,
    const occ::handle<NCollection_BaseAllocator>& theAllocator);

  //! Keeps storage of a destroyed node for reuse.
  //! @param[in] theNode storage returned by this pool
  void Free(void* theNode) noexcept
  {
    *static_cast<void**>(theNode) = myFreeNodes;
    myFreeNodes                   = theNode;
  }

  //! Returns all blocks to allocator and forgets kept nodes. Nodes must be destroyed before.
  //! @param[in] theAllocator allocator of owner
  Standard_EXPORT void Release(const occ::handle<NCollection_BaseAllocator>& theAllocator) noexcept;

  //! Exchanges content of two pools.
  void Swap(NCollection_NodePool& theOther) noexcept
  {
    std::swap(myBlocks, theOther.myBlocks);
    std::swap(myFreeNodes, theOther.myFreeNodes);
  }

private:
  //! Header of a block. Node storage follows it, so header size keeps alignment of any node.
  struct alignas(std::max_align_t) Block
  {
    Block*   Next;     //!< Older block
    uint32_t Capacity; //!< Number of nodes in block
    uint32_t Used;     //!< Number of nodes handed out
  };

private:
  Block* myBlocks    = nullptr; //!< Newest block
  void*  myFreeNodes = nullptr; //!< List of freed nodes
};

#endif // NCollection_NodePool_HeaderFile
