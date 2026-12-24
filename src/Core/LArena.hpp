#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

class LArena;
inline LArena* g_pFrameArena = nullptr;

/**
 * @brief Growable linear bump allocator with typed RAII destructor chaining for ephemeral frame
 *        data.
 * @note Non-trivially destructible objects are destroyed in reverse allocation order on reset().
 *       Allocated slabs are retained across reset() calls to avoid steady-state heap allocations.
 */
class LArena {
public:
    /**
     * @brief Allocates an initial backing slab of the requested capacity.
     * @param capacityBytes Initial slab size in bytes (defaults to 1 MiB).
     */
    explicit LArena(size_t capacityBytes = 1024 * 1024) {
        m_uCapacity = capacityBytes > 0 ? capacityBytes : 4096;
        m_pHead     = new SBlock{std::make_unique<std::byte[]>(m_uCapacity), m_uCapacity};
        m_pCurrent  = m_pHead;
    }

    ~LArena() {
        if (g_pFrameArena == this) g_pFrameArena = nullptr;
        reset();
        SBlock* block = m_pHead;
        while (block) {
            SBlock* next = block->pNext;
            delete block;
            block = next;
        }
    }

    LArena(const LArena&)            = delete;
    LArena& operator=(const LArena&) = delete;

    /**
     * @brief Reserves aligned raw storage, growing with a new slab if the current slab is full.
     * @param size Number of bytes to allocate.
     * @param align Alignment requirement in bytes (must be a power of two).
     * @return Pointer to aligned storage, or nullptr for invalid requests or allocation failure.
     */
    std::byte* allocate_bytes(size_t size, size_t align = alignof(std::max_align_t)) noexcept {
        if (align == 0) align = 1;
        if (!std::has_single_bit(align) || size > SIZE_MAX - align) return nullptr;

        while (m_pCurrent) {
            uintptr_t base    = reinterpret_cast<uintptr_t>(m_pCurrent->pData.get());
            size_t    aligned = ((base + m_pCurrent->uOffset + (align - 1)) & ~(align - 1)) - base;
            if (aligned <= m_pCurrent->uCapacity && size <= m_pCurrent->uCapacity - aligned) {
                std::byte* ptr = m_pCurrent->pData.get() + aligned;
                m_uUsed += (aligned - m_pCurrent->uOffset) + size;
                m_pCurrent->uOffset = aligned + size;
                return ptr;
            }

            if (m_pCurrent->pNext) {
                m_pCurrent = m_pCurrent->pNext;
                continue;
            }

            size_t nextCap = m_pCurrent->uCapacity * 2;
            size_t minNeed = size + align;
            if (nextCap < minNeed) nextCap = minNeed;
            if (nextCap > SIZE_MAX - m_uCapacity) return nullptr;

            SBlock* nextBlock = new (std::nothrow) SBlock{};
            if (!nextBlock) return nullptr;

            nextBlock->pData.reset(new (std::nothrow) std::byte[nextCap]);
            if (!nextBlock->pData) {
                delete nextBlock;
                return nullptr;
            }

            nextBlock->uCapacity = nextCap;
            m_pCurrent->pNext    = nextBlock;
            m_pCurrent           = nextBlock;
            m_uCapacity += nextCap;
        }

        return nullptr;
    }

    /**
     * @brief Constructs an object of type @p T in place inside the arena.
     * @tparam T Object type to construct.
     * @param args Constructor arguments forwarded to @p T.
     * @return Pointer to the constructed object, or nullptr on allocation failure.
     */
    template <typename T, typename... Args> T* allocate(Args&&... args) {
        std::byte* mem = allocate_bytes(sizeof(T), alignof(T));
        if (!mem) return nullptr;

        T* object = ::new (mem) T(std::forward<Args>(args)...);

        if constexpr (!std::is_trivially_destructible_v<T>) {
            using Holder    = SDtorHolder<T>;
            std::byte* node = allocate_bytes(sizeof(Holder), alignof(Holder));
            if (!node) {
                std::destroy_at(object);
                return nullptr;
            }
            auto* holder  = ::new (node) Holder(object);
            holder->pNext = m_pDtors;
            m_pDtors      = holder;
        }

        return object;
    }

    void reset() noexcept {
        while (m_pDtors) {
            IDtor* next = m_pDtors->pNext;
            m_pDtors->~IDtor();
            m_pDtors = next;
        }

        for (SBlock* block = m_pHead; block; block = block->pNext) {
            block->uOffset = 0;
        }

        m_pCurrent = m_pHead;
        m_uUsed    = 0;
    }

    size_t used() const noexcept { return m_uUsed; }

    size_t capacity() const noexcept { return m_uCapacity; }

private:
    struct SBlock {
        std::unique_ptr<std::byte[]> pData;
        size_t                       uCapacity = 0;
        size_t                       uOffset   = 0;
        SBlock*                      pNext     = nullptr;
    };

    struct IDtor {
        virtual ~IDtor() = default;
        IDtor* pNext     = nullptr;
    };

    template <typename T> struct SDtorHolder final : IDtor {
        T* pObj;

        explicit SDtorHolder(T* object) noexcept : pObj(object) {}
        ~SDtorHolder() override { pObj->~T(); }
    };

    SBlock* m_pHead     = nullptr;
    SBlock* m_pCurrent  = nullptr;
    size_t  m_uCapacity = 0;
    size_t  m_uUsed     = 0;
    IDtor*  m_pDtors    = nullptr;
};
