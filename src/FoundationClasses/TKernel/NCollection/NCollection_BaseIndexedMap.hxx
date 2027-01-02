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

#ifndef NCollection_BaseIndexedMap_HeaderFile
#define NCollection_BaseIndexedMap_HeaderFile

#include <NCollection_BaseMap.hxx>

#include <cstdint>

#if defined(_MSC_VER)
  #include <intrin.h>
#endif

//! Storage base of NCollection_IndexedMap and NCollection_IndexedDataMap.
//!
//! Nodes are kept in blocks. Node of index N sits at a computed place,
//! so no table of node pointers is needed.
//! @code
//!   one allocation   [ table of blocks ][ hash buckets ]    replaced on rehash
//!   block sizes      2, 2, 4, 4, 8, 8, ... nodes, then equal blocks of about 1 KB
//!   index (0-based)  0 1 | 2 3 | 4 5 6 7 | 8 9 10 11 | 12 ... 19 | 20 ... 27 | ...
//! @endcode
//! A node never moves when another node is added, so references to keys and items
//! stay valid on insertion and rehash. Removal by index and swap move content
//! of last or swapped node, so references to these two entries change meaning.
//!
//! Blocks come from map allocator. Clear() returns all of them,
//! so allocator can be reset after it.
//!
//! Adding and lookup are inline in map templates. Rehash, removal, swap and clear
//! are compiled once here and reach node types through IndexedNodeTraits.
class NCollection_BaseIndexedMap : public NCollection_BaseMap
{
protected:
  //! Constructor.
  //! @param[in] theNbBuckets initial number of buckets, table is allocated on first use
  //! @param[in] theAllocator allocator of node blocks, null for default one
  Standard_EXPORT NCollection_BaseIndexedMap(
    const size_t                                  theNbBuckets,
    const occ::handle<NCollection_BaseAllocator>& theAllocator);

  //! Destructor. Concrete map destroys nodes before by clearNodes().
  Standard_EXPORT ~NCollection_BaseIndexedMap();

  //! Operations on nodes of a concrete indexed map for storage code compiled once.
  //! Node class derives from NCollection_ListNode without other bases before it.
  struct IndexedNodeTraits
  {
    size_t NodeSize; //!< Size of node class, bytes

    uint32_t BlockLog; //!< blockLog() of node size

    //! Calls destructor of a node. Null if nodes need none.
    void (*Destroy)(NCollection_ListNode* theNode);

    //! Builds a node at thePlace from moved content of theSource
    //! with given index and chain link, and destroys theSource.
    void (*Relocate)(void*                 thePlace,
                     NCollection_ListNode* theSource,
                     const int             theIndex,
                     NCollection_ListNode* theNext);

    //! Exchanges key and item of two nodes. Index and chain link of each place stay.
    void (*SwapContent)(NCollection_ListNode* theNode1, NCollection_ListNode* theNode2);
  };

  //! Returns log2 of size of equal blocks for given node size.
  static constexpr uint32_t blockLog(const size_t theNodeSize) noexcept
  {
    uint32_t aLog = 1;
    while (aLog < 12 && (size_t(2) << aLog) * theNodeSize <= 1024)
    {
      ++aLog;
    }
    return aLog;
  }

  //! Returns position of highest set bit. theValue must not be zero.
  static uint32_t highBit(const uint32_t theValue) noexcept
  {
#if defined(_MSC_VER)
    unsigned long aPos;
    _BitScanReverse(&aPos, theValue);
    return static_cast<uint32_t>(aPos);
#else
    return 31u - static_cast<uint32_t>(__builtin_clz(theValue));
#endif
  }

  //! Converts 0-based node offset to block number and place in block.
  static void locate(const uint32_t theOffset,
                     const uint32_t theLog,
                     uint32_t&      theBlock,
                     uint32_t&      thePlace) noexcept
  {
    const uint32_t aGrowingPart = 4u * ((1u << theLog) - 1u);
    if (theOffset < aGrowingPart)
    {
      const uint32_t aPair  = highBit((theOffset >> 2) + 1);
      const uint32_t aRest  = theOffset - 4u * ((1u << aPair) - 1u);
      const uint32_t aShift = aPair + 1;
      theBlock              = 2 * aPair + (aRest >> aShift);
      thePlace              = aRest & ((1u << aShift) - 1u);
      return;
    }
    const uint32_t aRest = theOffset - aGrowingPart;
    theBlock             = 2 * theLog + (aRest >> theLog);
    thePlace             = aRest & ((1u << theLog) - 1u);
  }

  //! Returns number of nodes in a block.
  static uint32_t blockLength(const uint32_t theBlock, const uint32_t theLog) noexcept
  {
    return theBlock < 2 * theLog ? (2u << (theBlock >> 1)) : (1u << theLog);
  }

  //! Returns node of 1-based index in range 1 .. capacity.
  template <class TheNode>
  TheNode* nodeAt(const size_t theIndex) const noexcept
  {
    uint32_t aBlock = 0;
    uint32_t aPlace = 0;
    locate(static_cast<uint32_t>(theIndex - 1), blockLog(sizeof(TheNode)), aBlock, aPlace);
    return static_cast<TheNode*>(myBlocks[aBlock]) + aPlace;
  }

  //! Returns raw storage for node of index Size() + 1.
  template <class TheNode>
  void* appendSlot()
  {
    if (Size() >= myNbSlots)
    {
      appendBlock(sizeof(TheNode), blockLog(sizeof(TheNode)));
    }
    return nodeAt<TheNode>(Size() + 1);
  }

  //! Returns chain link that points to a node.
  NCollection_ListNode** linkTo(const NCollection_ListNode* theNode,
                                const size_t                theBucket) const noexcept
  {
    NCollection_ListNode** aLink = &myData1[theBucket];
    while (*aLink != theNode)
    {
      aLink = &(*aLink)->Next();
    }
    return aLink;
  }

  //! Grows bucket table for theExtent entries and links all nodes again. Nodes do not move.
  //! @param[in] theExtent expected number of entries
  //! @param[in] theTraits   node operations of concrete map
  //! @param[in] theBucketOf gives bucket of a node
  Standard_EXPORT void rehashNodes(const size_t             theExtent,
                                   const IndexedNodeTraits& theTraits,
                                   const NodeBucket         theBucketOf);

  //! Removes node of given index. Last node takes its place and index.
  //! @param[in] theIndex  1-based index in range 1 .. Size()
  //! @param[in] theTraits   node operations of concrete map
  //! @param[in] theBucketOf gives bucket of a node
  Standard_EXPORT void removeNode(const size_t             theIndex,
                                  const IndexedNodeTraits& theTraits,
                                  const NodeBucket         theBucketOf);

  //! Removes given node. Last node takes its place and index.
  //! @param[in] theNode   node to remove
  //! @param[in] theIndex  1-based index of node
  //! @param[in] theBucket bucket of node
  //! @param[in] theTraits   node operations of concrete map
  //! @param[in] theBucketOf gives bucket of a node
  Standard_EXPORT void removeNode(NCollection_ListNode*    theNode,
                                  const size_t             theIndex,
                                  const size_t             theBucket,
                                  const IndexedNodeTraits& theTraits,
                                  const NodeBucket         theBucketOf);

  //! Exchanges content of two nodes. Each index then refers to other key.
  //! @param[in] theIndex1 1-based index in range 1 .. Size()
  //! @param[in] theIndex2 1-based index in range 1 .. Size(), not equal to theIndex1
  //! @param[in] theTraits   node operations of concrete map
  //! @param[in] theBucketOf gives bucket of a node
  Standard_EXPORT void swapNodes(const size_t             theIndex1,
                                 const size_t             theIndex2,
                                 const IndexedNodeTraits& theTraits,
                                 const NodeBucket         theBucketOf);

  //! Destroys all nodes and sets size to zero.
  //! @param[in] theReleaseMemory if false, bucket table is kept
  //! @param[in] theTraits        node operations of concrete map
  Standard_EXPORT void clearNodes(const bool theReleaseMemory, const IndexedNodeTraits& theTraits);

  //! Exchange all data of two maps.
  Standard_EXPORT void exchangeIndexedMapsData(NCollection_BaseIndexedMap& theOther) noexcept;

private:
  //! Allocates next block of nodes.
  Standard_EXPORT void appendBlock(const size_t theNodeSize, const uint32_t theLog);

  //! Returns node of 1-based index for a node type known only at run time.
  NCollection_ListNode* nodeAt(const size_t             theIndex,
                               const IndexedNodeTraits& theTraits) const noexcept
  {
    uint32_t aBlock = 0;
    uint32_t aPlace = 0;
    locate(static_cast<uint32_t>(theIndex - 1), theTraits.BlockLog, aBlock, aPlace);
    return reinterpret_cast<NCollection_ListNode*>(static_cast<char*>(myBlocks[aBlock])
                                                   + aPlace * theTraits.NodeSize);
  }

  //! Installs a new allocation of block table and empty buckets.
  void installTables(const size_t theNbBuckets, const uint32_t theBlockCapacity);

  //! Returns all blocks to allocator and, if theReleaseTables is set, releases both tables.
  void releaseStorage(const bool theReleaseTables) noexcept;

private:
  void**   myBlocks        = nullptr; //!< Table of blocks, start of allocation shared with buckets
  uint32_t myNbBlocks      = 0;       //!< Number of allocated blocks
  uint32_t myBlockCapacity = 0;       //!< Length of table of blocks
  size_t   myNbSlots       = 0;       //!< Number of nodes that fit in allocated blocks
};

#endif // NCollection_BaseIndexedMap_HeaderFile
