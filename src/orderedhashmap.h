/*******************************************************************************
 * MIT License
 *
 * Copyright (c) 2025 David Verbree
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 *all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 ******************************************************************************/

#if !defined(ORDERED_HASH_MAP)
#define ORDERED_HASH_MAP

#include <algorithm>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace std
{
template <class Key,
    class T,
    class Hash = hash<Key>,
    class Pred = equal_to<Key>,
    class Allocator = allocator<pair<const Key, T>>>
class ordered_hash_map : public unordered_map<Key, T, Hash, Pred, Allocator>
{
  private:
    vector<Key> m_orderedKeys;

  public:
    void insert(const pair<const Key, T> &p)
    {
        // Only record the key when the map actually inserted a new element, so
        // a duplicate insert cannot desynchronize m_orderedKeys from size().
        const auto result = unordered_map<Key, T>::insert(p);
        if (result.second)
        {
            m_orderedKeys.push_back(p.first);
        }
    }

    typename vector<Key>::const_iterator ordered_begin() const
    {
        return m_orderedKeys.begin();
    }

    typename vector<Key>::const_iterator ordered_end() const
    {
        return m_orderedKeys.end();
    }

    T &operator[](size_t orderedIdx)
    {
        if (orderedIdx >= m_orderedKeys.size())
        {
            throw std::out_of_range("Ordered index out of range");
        }
        return unordered_map<Key, T>::operator[](m_orderedKeys[orderedIdx]);
    }

    const T &operator[](size_t orderedIdx) const
    {
        if (orderedIdx >= m_orderedKeys.size())
        {
            throw std::out_of_range("Ordered index out of range");
        }
        return unordered_map<Key, T>::at(m_orderedKeys[orderedIdx]);
    }

    Key key_at(size_t orderedIdx) const
    {
        if (orderedIdx >= m_orderedKeys.size())
        {
            throw std::out_of_range("Ordered index out of range");
        }
        return m_orderedKeys[orderedIdx];
    }

    void clear()
    {
        unordered_map<Key, T>::clear();
        m_orderedKeys.clear();
    }

    void remove(const Key &key)
    {
        unordered_map<Key, T>::erase(key);
        m_orderedKeys.erase(
            std::remove(m_orderedKeys.begin(), m_orderedKeys.end(), key),
            m_orderedKeys.end());
    }
};

} // namespace std

#endif // ORDERED_HASH_MAP
