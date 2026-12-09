#pragma once

#include <cstddef>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

// A least-recently-used cache bounded by entry count and by total cost in bytes.
// The overview label code keeps decoded icon surfaces (and failed loads, as cheap
// negative entries) here, so visiting many distinct icons can't grow the compositor's
// memory for the rest of the session. No Hyprland headers: unit-tested standalone.
namespace IconCache {

template <typename V>
class Lru {
  public:
    // Every entry also costs ENTRY_OVERHEAD, so a flood of failed loads (cost 0) is bounded too.
    static constexpr size_t ENTRY_OVERHEAD = 64;

    Lru(size_t maxEntries, size_t maxBytes) : m_maxEntries(maxEntries), m_maxBytes(maxBytes) {}

    // The cached value, refreshed as most recently used; nullopt on a miss.
    std::optional<V> get(const std::string& key) {
        const auto it = m_index.find(key);
        if (it == m_index.end())
            return std::nullopt;
        m_order.splice(m_order.begin(), m_order, it->second);
        return it->second->value;
    }

    // Insert or replace, then evict from the cold end until both limits hold. An entry
    // larger than the whole byte budget is not stored (the caller still has its value).
    void put(const std::string& key, V value, size_t bytes) {
        erase(key);
        const size_t cost = bytes + ENTRY_OVERHEAD;
        if (cost > m_maxBytes || m_maxEntries == 0)
            return;
        m_order.push_front({key, std::move(value), cost});
        m_index[key] = m_order.begin();
        m_bytes += cost;
        while (m_order.size() > m_maxEntries || m_bytes > m_maxBytes)
            erase(m_order.back().key);
    }

    size_t size() const { return m_order.size(); }
    size_t bytes() const { return m_bytes; }
    bool   contains(const std::string& key) const { return m_index.contains(key); }

  private:
    struct Entry {
        std::string key;
        V           value;
        size_t      cost;
    };

    void erase(const std::string& key) {
        const auto it = m_index.find(key);
        if (it == m_index.end())
            return;
        m_bytes -= it->second->cost;
        m_order.erase(it->second);
        m_index.erase(it);
    }

    size_t                                                       m_maxEntries;
    size_t                                                       m_maxBytes;
    size_t                                                       m_bytes = 0;
    std::list<Entry>                                             m_order; // front = most recently used
    std::unordered_map<std::string, typename std::list<Entry>::iterator> m_index;
};

} // namespace IconCache
