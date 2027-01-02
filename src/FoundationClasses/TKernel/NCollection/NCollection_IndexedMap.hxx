// Created on: 2002-04-24
// Created by: Alexander KARTOMIN (akm)
// Copyright (c) 2002-2014 OPEN CASCADE SAS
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

#ifndef NCollection_IndexedMap_HeaderFile
#define NCollection_IndexedMap_HeaderFile

#include <NCollection_BaseIndexedMap.hxx>
#include <NCollection_TListNode.hxx>
#include <NCollection_ItemsView.hxx>
#include <Standard_NoSuchObject.hxx>

#include <NCollection_DefaultHasher.hxx>

#include <Standard_OutOfRange.hxx>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>
#include <type_traits>
#include <utility>

//! An indexed map stores keys and binds an index to each of them.
//! Indices are in range 1 .. Extent(). A new key gets index Extent() + 1.
//! A key is found by its index in constant time and an index by its key through hashing.
//!
//! Keys are kept in blocks addressed by index, see NCollection_BaseIndexedMap.
//! A reference to a key stays valid when other keys are added.
//! RemoveFromIndex(), RemoveKey() and Swap() move keys between indices.
//! After them a reference to removed, last or swapped key must not be used.
//! Key type needs move or copy constructor that does not throw.
//! @code
//!   NCollection_IndexedMap<int> aMap;
//!   const int anIndex = aMap.Add(42);      // 1
//!   const int aKey    = aMap.FindKey(1);   // 42
//!   for (const int aValue : aMap) { ... }  // index order
//! @endcode
template <class TheKeyType, class Hasher = NCollection_DefaultHasher<TheKeyType>>
class NCollection_IndexedMap : public NCollection_BaseIndexedMap
{
public:
  //! STL-compliant typedef for key type
  typedef TheKeyType key_type;
  typedef TheKeyType value_type;
  using size_type       = size_t;
  using difference_type = std::ptrdiff_t;
  using reference       = const TheKeyType&;
  using const_reference = const TheKeyType&;
  using pointer         = const TheKeyType*;
  using const_pointer   = const TheKeyType*;

protected:
  //! Node of indexed map. Key and index are fields of one class,
  //! so index takes padding after a small key.
  class IndexedMapNode : public NCollection_ListNode
  {
  public:
    //! Constructor with 'Next'
    IndexedMapNode(const TheKeyType& theKey1, const int theIndex, NCollection_ListNode* theNext1)
        : NCollection_ListNode(theNext1),
          myKey1(theKey1),
          myIndex(theIndex)
    {
    }

    //! Constructor with 'Next'
    IndexedMapNode(TheKeyType&& theKey1, const int theIndex, NCollection_ListNode* theNext1)
        : NCollection_ListNode(theNext1),
          myKey1(std::forward<TheKeyType>(theKey1)),
          myIndex(theIndex)
    {
    }

    //! Constructor with in-place key construction
    template <typename... Args>
    IndexedMapNode(std::in_place_t,
                   const int             theIndex,
                   NCollection_ListNode* theNext1,
                   Args&&... theArgs)
        : NCollection_ListNode(theNext1),
          myKey1(std::forward<Args>(theArgs)...),
          myIndex(theIndex)
    {
    }

    //! Key1
    TheKeyType& Key1() noexcept { return myKey1; }

    //! Key1
    const TheKeyType& Key1() const noexcept { return myKey1; }

    //! Index
    int& Index() noexcept { return myIndex; }

    //! Builds node at thePlace from moved key of theSource and destroys theSource.
    static IndexedMapNode* relocate(void*                 thePlace,
                                    IndexedMapNode&       theSource,
                                    const int             theIndex,
                                    NCollection_ListNode* theNext)
    {
      IndexedMapNode* aNode =
        ::new (thePlace) IndexedMapNode(std::move(theSource.Key1()), theIndex, theNext);
      theSource.~IndexedMapNode();
      return aNode;
    }

  private:
    TheKeyType myKey1;  //!< Key
    int        myIndex; //!< 1-based index
  };

public:
  using iterator = NCollection_BaseMap::IndexedIterator<NCollection_IndexedMap, TheKeyType, true>;
  using const_iterator = iterator;

  //! Legacy OCCT cursor backed by the standard iterator state.
  class Iterator : public iterator
  {
  public:
    Iterator() noexcept = default;

    explicit Iterator(const NCollection_IndexedMap& theMap) noexcept
        : iterator(theMap)
    {
    }

    bool More() const noexcept { return iterator::More(); }

    void Next() noexcept { ++(*this); }

    const TheKeyType& Value() const
    {
      Standard_NoSuchObject_Raise_if(!More(), "NCollection_IndexedMap::Iterator::Value");
      return iterator::operator*();
    }

    bool IsEqual(const Iterator& theOther) const noexcept
    {
      return iterator::operator==(static_cast<const iterator&>(theOther));
    }

    int Index() const noexcept { return static_cast<int>(iterator::Index()); }
  };

  //! Returns an iterator pointing to the first element in the map.
  iterator begin() noexcept { return iterator(*this); }

  //! Returns a const iterator pointing to the first element in the map.
  const_iterator begin() const noexcept { return const_iterator(*this); }

  //! Returns an iterator referring to the past-the-end element in the map.
  iterator end() noexcept { return iterator(*this, Size() + 1); }

  //! Returns a const iterator referring to the past-the-end element in the map.
  const_iterator end() const noexcept { return const_iterator(*this, Size() + 1); }

  //! Returns a const iterator pointing to the first element in the map.
  const_iterator cbegin() const noexcept { return const_iterator(*this); }

  //! Returns a const iterator referring to the past-the-end element in the map.
  const_iterator cend() const noexcept { return const_iterator(*this, Size() + 1); }

public:
  // **************** Key-index pair iteration support for structured bindings

  //! Key-index pair reference for structured binding support.
  //! Enables: for (auto [key, index] : map.IndexedItems())
  using KeyIndexRef = NCollection_ItemsView::KeyIndexRef<TheKeyType>;

private:
  //! Extractor for key-index pairs
  struct IndexedItemsExtractor
  {
    template <class TheIterator>
    static KeyIndexRef Extract(const TheIterator& theIter)
    {
      return {theIter.Key(), static_cast<int>(theIter.Index())};
    }
  };

public:
  //! View class for key-index pair iteration.
  using IndexedItemsView =
    NCollection_ItemsView::View<NCollection_IndexedMap, KeyIndexRef, IndexedItemsExtractor, true>;

  //! Returns a view for key-index pair iteration.
  //! Usage: for (auto [aKey, anIndex] : aMap.IndexedItems())
  IndexedItemsView IndexedItems() const { return IndexedItemsView(*this); }

public:
  // ---------- PUBLIC METHODS ------------

  //! Empty constructor.
  NCollection_IndexedMap()
      : NCollection_BaseIndexedMap(1, occ::handle<NCollection_BaseAllocator>())
  {
  }

  //! Constructor
  explicit NCollection_IndexedMap(
    const size_t                                  theNbBuckets,
    const occ::handle<NCollection_BaseAllocator>& theAllocator = nullptr)
      : NCollection_BaseIndexedMap(theNbBuckets, theAllocator)
  {
  }

  //! Constructor (legacy int-taking).
  explicit NCollection_IndexedMap(
    const int                                     theNbBuckets,
    const occ::handle<NCollection_BaseAllocator>& theAllocator = nullptr)
      : NCollection_IndexedMap(NCollection_BaseMap::nbBucketsFromInt(theNbBuckets), theAllocator)
  {
  }

  //! Constructor with custom hasher (copy).
  //! @param theHasher custom hasher instance
  //! @param theNbBuckets initial number of buckets
  //! @param theAllocator custom memory allocator
  explicit NCollection_IndexedMap(
    const Hasher&                                 theHasher,
    const size_t                                  theNbBuckets = 1,
    const occ::handle<NCollection_BaseAllocator>& theAllocator = nullptr)
      : NCollection_BaseIndexedMap(theNbBuckets, theAllocator),
        myHasher(theHasher)
  {
  }

  //! Constructor with custom hasher (copy, legacy int-taking).
  explicit NCollection_IndexedMap(
    const Hasher&                                 theHasher,
    const int                                     theNbBuckets,
    const occ::handle<NCollection_BaseAllocator>& theAllocator = nullptr)
      : NCollection_IndexedMap(theHasher,
                               NCollection_BaseMap::nbBucketsFromInt(theNbBuckets),
                               theAllocator)
  {
  }

  //! Constructor with custom hasher (move).
  //! @param theHasher custom hasher instance (moved)
  //! @param theNbBuckets initial number of buckets
  //! @param theAllocator custom memory allocator
  explicit NCollection_IndexedMap(
    Hasher&&                                      theHasher,
    const size_t                                  theNbBuckets = 1,
    const occ::handle<NCollection_BaseAllocator>& theAllocator = nullptr)
      : NCollection_BaseIndexedMap(theNbBuckets, theAllocator),
        myHasher(std::move(theHasher))
  {
  }

  //! Constructor with custom hasher (move, legacy int-taking).
  explicit NCollection_IndexedMap(
    Hasher&&                                      theHasher,
    const int                                     theNbBuckets,
    const occ::handle<NCollection_BaseAllocator>& theAllocator = nullptr)
      : NCollection_IndexedMap(std::move(theHasher),
                               NCollection_BaseMap::nbBucketsFromInt(theNbBuckets),
                               theAllocator)
  {
  }

  //! Copy constructor
  NCollection_IndexedMap(const NCollection_IndexedMap& theOther)
      : NCollection_BaseIndexedMap(theOther.NbBuckets(), theOther.myAllocator),
        myHasher(theOther.myHasher)
  {
    *this = theOther;
  }

  //! Move constructor
  NCollection_IndexedMap(NCollection_IndexedMap&& theOther) noexcept(
    std::is_nothrow_move_constructible<Hasher>::value)
      : NCollection_BaseIndexedMap(theOther.NbBuckets(), theOther.myAllocator),
        myHasher(std::move(theOther.myHasher))
  {
    exchangeIndexedMapsData(theOther);
  }

  //! Exchange the content of two maps without re-allocations.
  //! Notice that allocators will be swapped as well!
  void Exchange(NCollection_IndexedMap& theOther) noexcept(
    noexcept(std::swap(std::declval<Hasher&>(), std::declval<Hasher&>())))
  {
    std::swap(myHasher, theOther.myHasher);
    this->exchangeIndexedMapsData(theOther);
  }

  //! Returns const reference to the hasher.
  const Hasher& GetHasher() const noexcept { return myHasher; }

  //! Assign.
  //! This method does not change the internal allocator.
  NCollection_IndexedMap& Assign(const NCollection_IndexedMap& theOther)
  {
    if (this == &theOther)
      return *this;

    Clear();
    int anExt = theOther.Extent();
    if (anExt)
    {
      ReSize(anExt);
      for (int anIndexIter = 1; anIndexIter <= anExt; ++anIndexIter)
      {
        const TheKeyType& aKey1 = theOther.FindKey(anIndexIter);
        const size_t      iK1   = hashCode(aKey1, NbBuckets());
        IndexedMapNode*   pNode = ::new (this->template appendSlot<IndexedMapNode>())
          IndexedMapNode(aKey1, anIndexIter, myData1[iK1]);
        myData1[iK1] = pNode;
        increment();
      }
    }
    return *this;
  }

  //! Assignment operator
  NCollection_IndexedMap& operator=(const NCollection_IndexedMap& theOther)
  {
    return Assign(theOther);
  }

  //! Move operator
  NCollection_IndexedMap& operator=(NCollection_IndexedMap&& theOther) noexcept(
    noexcept(std::swap(std::declval<Hasher&>(), std::declval<Hasher&>())))
  {
    if (this == &theOther)
      return *this;
    std::swap(myHasher, theOther.myHasher);
    exchangeIndexedMapsData(theOther);
    return *this;
  }

  //! Same as ReSize().
  //! @param[in] theN expected number of entries
  void Reserve(const size_t theN) { ReSize(theN); }

  //! Grows bucket table for given number of keys. Keys do not move.
  //! @param[in] theExtent expected number of keys
  void ReSize(const size_t theExtent) { this->rehashNodes(theExtent, nodeTraits(), &bucketOfNode); }

  void ReSize(const int theExtent) { ReSize(static_cast<size_t>(theExtent < 0 ? 0 : theExtent)); }

  //! Add adds a new key to the map.
  //! @param theKey1 key to add
  //! @return index of the key (new or existing)
  int Add(const TheKeyType& theKey1) { return addImpl(theKey1, std::false_type{}); }

  //! Add adds a new key to the map.
  //! @param theKey1 key to add
  //! @return index of the key (new or existing)
  int Add(TheKeyType&& theKey1) { return addImpl(std::move(theKey1), std::false_type{}); }

  //! Added: add a new key if not yet in the map, and return
  //! reference to either newly added or previously existing key.
  //! @param theKey1 key to add
  //! @return const reference to the key in the map
  const TheKeyType& Added(const TheKeyType& theKey1) { return addImpl(theKey1, std::true_type{}); }

  //! Added: add a new key if not yet in the map, and return
  //! reference to either newly added or previously existing key.
  //! @param theKey1 key to add
  //! @return const reference to the key in the map
  const TheKeyType& Added(TheKeyType&& theKey1)
  {
    return addImpl(std::move(theKey1), std::true_type{});
  }

  //! Emplace constructs key in-place; if key exists, destroys and reconstructs.
  //! @param theArgs arguments forwarded to key constructor
  //! @return index of the key (new or existing)
  template <typename... Args>
  int Emplace(Args&&... theArgs)
  {
    return emplaceImpl(std::false_type{}, std::false_type{}, std::forward<Args>(theArgs)...);
  }

  //! Emplaced constructs key in-place; if key exists, overwrites.
  //! @param theArgs arguments forwarded to key constructor
  //! @return const reference to the key in the map
  template <typename... Args>
  const TheKeyType& Emplaced(Args&&... theArgs)
  {
    return emplaceImpl(std::false_type{}, std::true_type{}, std::forward<Args>(theArgs)...);
  }

  //! TryEmplace constructs key in-place only if not already present.
  //! @param theArgs arguments forwarded to key constructor
  //! @return index of the key (new or existing)
  template <typename... Args>
  int TryEmplace(Args&&... theArgs)
  {
    return emplaceImpl(std::true_type{}, std::false_type{}, std::forward<Args>(theArgs)...);
  }

  //! TryEmplaced constructs key in-place only if not already present.
  //! @param theArgs arguments forwarded to key constructor
  //! @return const reference to the key (existing or newly added)
  template <typename... Args>
  const TheKeyType& TryEmplaced(Args&&... theArgs)
  {
    return emplaceImpl(std::true_type{}, std::true_type{}, std::forward<Args>(theArgs)...);
  }

  //! Contains
  bool Contains(const TheKeyType& theKey1) const
  {
    IndexedMapNode* p;
    return lookup(theKey1, p);
  }

  //! Contained returns optional const reference to the key in the map.
  //! Returns std::nullopt if the key is not found.
  std::optional<std::reference_wrapper<const TheKeyType>> Contained(const TheKeyType& theKey1) const
  {
    IndexedMapNode* p;
    if (!lookup(theKey1, p))
      return std::nullopt;
    return std::cref(p->Key1());
  }

  //! Substitute
  void Substitute(const size_t theIndex, const TheKeyType& theKey1)
  {
    Standard_OutOfRange_Raise_if(theIndex == 0 || theIndex > Size(),
                                 "NCollection_IndexedMap::Substitute : "
                                 "Index is out of range");

    // check if theKey1 is not already in the map
    IndexedMapNode* aNode;
    size_t          aHash;
    if (lookup(theKey1, aNode, aHash))
    {
      if (static_cast<size_t>(aNode->Index()) != theIndex)
      {
        throw Standard_DomainError("NCollection_IndexedMap::Substitute : "
                                   "Attempt to substitute existing key");
      }
      aNode->Key1() = theKey1;
      return;
    }
    // Find the node for the index I
    aNode = this->template nodeAt<IndexedMapNode>(theIndex);

    // remove the old key
    *linkTo(aNode, hashCode(aNode->Key1(), NbBuckets())) = aNode->Next();

    // update the node
    aNode->Key1()  = theKey1;
    aNode->Next()  = myData1[aHash];
    myData1[aHash] = aNode;
  }

  void Substitute(const int theIndex, const TheKeyType& theKey1)
  {
    Standard_OutOfRange_Raise_if(theIndex < 0,
                                 "NCollection_IndexedMap::Substitute: negative index");
    Substitute(static_cast<size_t>(theIndex), theKey1);
  }

  //! Swaps two elements with the given indices.
  //! Keys move, so references to both keys then refer to other key.
  void Swap(const size_t theIndex1, const size_t theIndex2)
  {
    Standard_OutOfRange_Raise_if(theIndex1 == 0 || theIndex1 > Size() || theIndex2 == 0
                                   || theIndex2 > Size(),
                                 "NCollection_IndexedMap::Swap");

    if (theIndex1 == theIndex2)
    {
      return;
    }

    this->swapNodes(theIndex1, theIndex2, nodeTraits(), &bucketOfNode);
  }

  void Swap(const int theIndex1, const int theIndex2)
  {
    Standard_OutOfRange_Raise_if(theIndex1 < 0 || theIndex2 < 0,
                                 "NCollection_IndexedMap::Swap: negative index");
    Swap(static_cast<size_t>(theIndex1), static_cast<size_t>(theIndex2));
  }

  //! RemoveLast
  void RemoveLast()
  {
    const size_t aLastIndex = Size();
    Standard_OutOfRange_Raise_if(aLastIndex == 0, "NCollection_IndexedMap::RemoveLast");

    this->removeNode(aLastIndex, nodeTraits(), &bucketOfNode);
  }

  //! Remove the key of the given index.
  //! Caution! Last key is moved to given index.
  void RemoveFromIndex(const size_t theIndex)
  {
    Standard_OutOfRange_Raise_if(theIndex == 0 || theIndex > Size(),
                                 "NCollection_IndexedMap::RemoveFromIndex");
    this->removeNode(theIndex, nodeTraits(), &bucketOfNode);
  }

  void RemoveFromIndex(const int theIndex)
  {
    Standard_OutOfRange_Raise_if(theIndex < 0,
                                 "NCollection_IndexedMap::RemoveFromIndex: negative index");
    RemoveFromIndex(static_cast<size_t>(theIndex));
  }

  //! Remove the given key.
  //! Caution! Last key is moved to index of removed key.
  //! @return true if key was in map
  bool RemoveKey(const TheKeyType& theKey1)
  {
    IndexedMapNode* aNode;
    size_t          aHash;
    if (!lookup(theKey1, aNode, aHash))
    {
      return false;
    }
    this->removeNode(aNode,
                     static_cast<size_t>(aNode->Index()),
                     aHash,
                     nodeTraits(),
                     &bucketOfNode);
    return true;
  }

  //! FindKey
  const TheKeyType& FindKey(const size_t theIndex) const
  {
    Standard_OutOfRange_Raise_if(theIndex == 0 || theIndex > Size(),
                                 "NCollection_IndexedMap::FindKey");
    return this->template nodeAt<IndexedMapNode>(theIndex)->Key1();
  }

  const TheKeyType& FindKey(const int theIndex) const
  {
    Standard_OutOfRange_Raise_if(theIndex < 0, "NCollection_IndexedMap::FindKey: negative index");
    return FindKey(static_cast<size_t>(theIndex));
  }

  //! operator ()
  const TheKeyType& operator()(const size_t theIndex) const { return FindKey(theIndex); }

  const TheKeyType& operator()(const int theIndex) const { return FindKey(theIndex); }

  //! FindIndex
  int FindIndex(const TheKeyType& theKey1) const
  {
    IndexedMapNode* aNode;
    if (lookup(theKey1, aNode))
    {
      return aNode->Index();
    }
    return 0;
  }

  //! Clear data. If doReleaseMemory is false then the table of
  //! buckets is not released and will be reused.
  void Clear(const bool doReleaseMemory = false)
  {
    this->clearNodes(doReleaseMemory, nodeTraits());
  }

  //! Clear data and reset allocator
  void Clear(const occ::handle<NCollection_BaseAllocator>& theAllocator)
  {
    Clear(theAllocator != this->myAllocator);
    this->myAllocator =
      (!theAllocator.IsNull() ? theAllocator : NCollection_BaseAllocator::CommonBaseAllocator());
  }

  //! Destructor
  ~NCollection_IndexedMap() { Clear(true); }

protected:
  //! Lookup for particular key in map.
  //! @param[in] theKey key to compute hash
  //! @param[out] theNode the detected node with equal key. Can be null.
  //! @param[out] theHash computed bounded hash code for current key.
  //! @return true if key is found
  bool lookup(const TheKeyType& theKey, IndexedMapNode*& theNode, size_t& theHash) const
  {
    theHash = hashCode(theKey, NbBuckets());
    if (IsEmpty())
      return false; // Not found
    for (theNode = (IndexedMapNode*)myData1[theHash]; theNode;
         theNode = (IndexedMapNode*)theNode->Next())
    {
      if (isEqual(theNode->Key1(), theKey))
        return true;
    }
    return false; // Not found
  }

  //! Lookup for particular key in map.
  //! @param[in] theKey key to compute hash
  //! @param[out] theNode the detected node with equal key. Can be null.
  //! @return true if key is found
  bool lookup(const TheKeyType& theKey, IndexedMapNode*& theNode) const
  {
    if (IsEmpty())
      return false; // Not found
    for (theNode = (IndexedMapNode*)myData1[hashCode(theKey, NbBuckets())]; theNode;
         theNode = (IndexedMapNode*)theNode->Next())
    {
      if (isEqual(theNode->Key1(), theKey))
      {
        return true;
      }
    }
    return false; // Not found
  }

  //! Returns bucket of a node.
  static size_t bucketOfNode(const NCollection_ListNode* theNode,
                             const NCollection_BaseMap&  theMap,
                             const size_t                theNbBuckets)
  {
    return static_cast<const NCollection_IndexedMap&>(theMap).hashCode(
      static_cast<const IndexedMapNode*>(theNode)->Key1(),
      theNbBuckets);
  }

  //! Calls destructor of a node.
  static void destroyNode(NCollection_ListNode* theNode)
  {
    static_cast<IndexedMapNode*>(theNode)->~IndexedMapNode();
  }

  //! Builds a node at thePlace from moved content of theSource and destroys theSource.
  static void relocateNode(void*                 thePlace,
                           NCollection_ListNode* theSource,
                           const int             theIndex,
                           NCollection_ListNode* theNext)
  {
    IndexedMapNode::relocate(thePlace, *static_cast<IndexedMapNode*>(theSource), theIndex, theNext);
  }

  //! Exchanges content of two nodes. Index and chain link of each place stay.
  static void swapNodeContent(NCollection_ListNode* theNode1, NCollection_ListNode* theNode2)
  {
    IndexedMapNode* const                 aNode1 = static_cast<IndexedMapNode*>(theNode1);
    IndexedMapNode* const                 aNode2 = static_cast<IndexedMapNode*>(theNode2);
    const int                             anIdx1 = aNode1->Index();
    const int                             anIdx2 = aNode2->Index();
    NCollection_ListNode*                 aNext1 = aNode1->Next();
    NCollection_ListNode*                 aNext2 = aNode2->Next();
    alignas(IndexedMapNode) unsigned char aBuffer[sizeof(IndexedMapNode)];
    IndexedMapNode* aTemp = IndexedMapNode::relocate(aBuffer, *aNode1, 0, nullptr);
    IndexedMapNode::relocate(aNode1, *aNode2, anIdx1, aNext1);
    IndexedMapNode::relocate(aNode2, *aTemp, anIdx2, aNext2);
  }

  //! Returns node operations for storage code of base class.
  static const IndexedNodeTraits& nodeTraits() noexcept
  {
    static constexpr IndexedNodeTraits THE_TRAITS = {
      sizeof(IndexedMapNode),
      blockLog(sizeof(IndexedMapNode)),
      std::is_trivially_destructible<IndexedMapNode>::value ? nullptr : &destroyNode,
      &relocateNode,
      &swapNodeContent};
    return THE_TRAITS;
  }

  bool isEqual(const TheKeyType& theKey1, const TheKeyType& theKey2) const
  {
    return myHasher(theKey1, theKey2);
  }

  size_t hashCode(const TheKeyType& theKey, const size_t theUpperBound) const
  {
    return bucketIndex(myHasher(theKey), theUpperBound);
  }

  //! Implementation helper for Add/Added (uses TryEmplace behavior - no modification on existing).
  //! @tparam K forwarding reference type for key
  //! @tparam ReturnRef if true, returns const reference to key; if false, returns int (index)
  //! @param theKey1 key to add
  //! @return int (Add) or const TheKeyType& (Added)
  template <typename K, bool ReturnRef>
  auto addImpl(K&& theKey1, std::bool_constant<ReturnRef>)
    -> std::conditional_t<ReturnRef, const TheKeyType&, int>
  {
    if (resizable())
    {
      ReSize(Extent() + 1);
    }
    IndexedMapNode* aNode;
    size_t          aHash;
    if (lookup(theKey1, aNode, aHash))
    {
      if constexpr (ReturnRef)
        return aNode->Key1();
      else
        return aNode->Index();
    }
    const int aNewIndex = Extent() + 1;
    aNode               = ::new (this->template appendSlot<IndexedMapNode>())
      IndexedMapNode(std::forward<K>(theKey1), aNewIndex, myData1[aHash]);
    myData1[aHash] = aNode;
    increment();
    if constexpr (ReturnRef)
      return aNode->Key1();
    else
      return aNewIndex;
  }

  //! Implementation helper for Emplace/Emplaced.
  //! @tparam IsTry if true, does not modify existing; if false, overwrites
  //! @tparam ReturnRef if true, returns const reference to key; if false, returns int (index)
  //! @param theArgs arguments forwarded to key constructor
  //! @return int or const TheKeyType& depending on ReturnRef
  template <bool IsTry, bool ReturnRef, typename... Args>
  auto emplaceImpl(std::bool_constant<IsTry>, std::bool_constant<ReturnRef>, Args&&... theArgs)
    -> std::conditional_t<ReturnRef, const TheKeyType&, int>
  {
    if (resizable())
      ReSize(Extent() + 1);
    // First construct the key to compute hash and check for existence
    TheKeyType      aTempKey(std::forward<Args>(theArgs)...);
    IndexedMapNode* aNode;
    size_t          aHash;
    if (lookup(aTempKey, aNode, aHash))
    {
      if constexpr (!IsTry)
        aNode->Key1() = std::move(aTempKey);
      if constexpr (ReturnRef)
        return aNode->Key1();
      else
        return aNode->Index();
    }
    const int aNewIndex = Extent() + 1;
    aNode               = ::new (this->template appendSlot<IndexedMapNode>())
      IndexedMapNode(std::move(aTempKey), aNewIndex, myData1[aHash]);
    myData1[aHash] = aNode;
    increment();
    if constexpr (ReturnRef)
      return aNode->Key1();
    else
      return aNewIndex;
  }

  Hasher myHasher;
};

#endif
