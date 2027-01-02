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

#ifndef NCollection_BaseNodeMap_HeaderFile
#define NCollection_BaseNodeMap_HeaderFile

#include <NCollection_BaseMap.hxx>
#include <NCollection_NodePool.hxx>

//! Storage base of hash maps that keep each entry in a separate node linked into a bucket chain.
//! These are NCollection_Map, NCollection_DataMap, NCollection_DoubleMap, NCollection_OrderedMap
//! and NCollection_OrderedDataMap.
//!
//! Class owns bucket table and nodes. Nodes come from map allocator in blocks
//! of NCollection_NodePool, so a node has no allocation header.
//! A removed node is kept and reused by next insertion.
//! Clear() returns all node blocks to allocator, so allocator can be reset after it.
//!
//! A node never moves, so references to keys and items stay valid until entry is removed.
//! Rehash and clear are compiled once here and reach node types through function pointers.
class NCollection_BaseNodeMap : public NCollection_BaseMap
{
protected:
  //! Constructor.
  //! @param[in] theNbBuckets initial number of buckets, table is allocated on first use
  //! @param[in] theAllocator allocator of nodes, null for default one
  NCollection_BaseNodeMap(const size_t                                  theNbBuckets,
                          const occ::handle<NCollection_BaseAllocator>& theAllocator)
      : NCollection_BaseMap(theNbBuckets, theAllocator)
  {
  }

  //! Destructor. Concrete map destroys nodes before by clearNodes().
  Standard_EXPORT ~NCollection_BaseNodeMap();

  //! Returns storage for one node.
  //! @param[in] theNodeSize size of node in bytes, same in all calls for one map
  void* allocateNode(const size_t theNodeSize)
  {
    void* aNode = myPool.Allocate(theNodeSize);
    return aNode != nullptr ? aNode : allocateNodeSlow(theNodeSize);
  }

  //! Keeps storage of a destroyed node for reuse by allocateNode().
  void freeNode(void* theNode) noexcept { myPool.Free(theNode); }

  //! Grows bucket table for theExtent entries and links all nodes again. Nodes do not move.
  //! @param[in] theExtent expected number of entries
  //! @param[in] theBucketOf gives bucket of a node
  Standard_EXPORT void rehashNodes(const size_t theExtent, const NodeBucket theBucketOf);

  //! Destroys all nodes and sets size to zero.
  //! @param[in] theReleaseMemory if false, bucket table is kept
  //! @param[in] theDestroy       destructor of a node, null if nodes need none
  Standard_EXPORT void clearNodes(const bool theReleaseMemory, const NodeDestructor theDestroy);

  //! Exchanges all data of two maps, allocators included.
  void exchangeMapsData(NCollection_BaseNodeMap& theOther) noexcept
  {
    NCollection_BaseMap::exchangeMapsData(theOther);
    myPool.Swap(theOther.myPool);
  }

private:
  //! Allocates a new block of nodes.
  Standard_EXPORT void* allocateNodeSlow(const size_t theNodeSize);

private:
  NCollection_NodePool myPool; //!< Node blocks and removed nodes
};

#endif // NCollection_BaseNodeMap_HeaderFile
