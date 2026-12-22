#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

/**
 * @brief Linear bump allocator with typed RAII destructor chaining for ephemeral frame data.
 * @note Non-trivially destructible objects are destroyed in reverse allocation order on reset().
 */
class LArena {
public:
    /**
     * @brief Allocates a contiguous backing buffer of the requested capacity.
     * @param capacityBytes Total arena size in bytes (defaults to 1 MiB).
     */
    explicit LArena(size_t capacityBytes = 1024 * 1024) : m_uCapacity(capacityBytes) {
        m_pBase = std::make_unique<std::byte[]>(m_uCapacity);
    }

    ~LArena() { reset(); }

    LArena(const LArena&)            = delete;
    LArena& operator=(const LArena&) = delete;

    /**
     * @brief Reserves aligned raw storage from the linear buffer.
     * @param size Number of bytes to allocate.
     * @param align Alignment requirement in bytes (must be a power of two).
     * @return Pointer to aligned storage, or nullptr if capacity would be exceeded.
     */
    std::byte* allocate_bytes(size_t size, size_t align = alignof(std::max_align_t)) noexcept {
        size_t aligned = (m_uOffset + (align - 1)) & ~(align - 1);
        if (aligned + size > m_uCapacity) {
            std::fprintf(stderr, "[Arena] Out of memory (%zu + %zu > %zu)\n", aligned, size,
                         m_uCapacity);
            return nullptr;
        }

        std::byte* ptr = m_pBase.get() + aligned;
        m_uOffset      = aligned + size;
        return ptr;
    }

    /**
     * @brief Constructs an object of type @p T in place inside the arena.
     * @tparam T Object type to construct.
     * @param args Constructor arguments forwarded to @p T.
     * @return Pointer to the constructed object, or nullptr on exhaustion.
     */
    template <typename T, typename... Args> T* allocate(Args&&... args) {
        std::byte* mem = allocate_bytes(sizeof(T), alignof(T));
        if (!mem) return nullptr;

        T* object = ::new (mem) T(std::forward<Args>(args)...);

        if constexpr (!std::is_trivially_destructible_v<T>) {
            using Holder    = SDtorHolder<T>;
            std::byte* node = allocate_bytes(sizeof(Holder), alignof(Holder));
            if (node) {
                auto* holder  = ::new (node) Holder(object);
                holder->pNext = m_pDtors;
                m_pDtors      = holder;
            }
        }

        return object;
    }

    void reset() noexcept {
        while (m_pDtors) {
            IDtor* next = m_pDtors->pNext;
            m_pDtors->~IDtor();
            m_pDtors = next;
        }

        m_uOffset = 0;
    }

    size_t used() const noexcept { return m_uOffset; }

    size_t capacity() const noexcept { return m_uCapacity; }

private:
    struct IDtor {
        virtual ~IDtor() = default;
        IDtor* pNext     = nullptr;
    };

    template <typename T> struct SDtorHolder final : IDtor {
        T* pObj;

        explicit SDtorHolder(T* object) noexcept : pObj(object) {}
        ~SDtorHolder() override { pObj->~T(); }
    };

    std::unique_ptr<std::byte[]> m_pBase;
    size_t                       m_uCapacity = 0;
    size_t                       m_uOffset   = 0;
    IDtor*                       m_pDtors    = nullptr;
};

inline LArena* g_pFrameArena = nullptr;
