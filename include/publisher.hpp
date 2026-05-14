#pragma once

#include <array>
#include <cstddef>
#include <optional>

namespace feed::anomalies_handler
{
    template <typename T, std::size_t Capacity>
    class RingBuffer
    {
        public:
            bool push(const T& value)
            {
                const std::size_t next = (write_index_ + 1) % Capacity;

                if(next == read_index_)
                {
                    dropped_++;
                    return false; // full
                }

                buffer_[write_index_] = value;
                write_index_ = next;
                size_++;
                return true;
            }

            std::optional<T> pop()
            {
                if(read_index_ == write_index_)
                {
                    return std::nullopt; // empty
                }

                T value = buffer_[read_index_];
                read_index_ = (read_index_ + 1) % Capacity;
                size_--;
                return value;
            }

            std::size_t size() const { return size_; }
            std::size_t capacity() const { return Capacity; }
            std::size_t dropped() const { return dropped_; }

            bool empty() const { return read_index_ == write_index_;}
        private:
            std::array<T, Capacity> buffer_{};
            std::size_t read_index_{0};
            std::size_t write_index_{0};
            std::size_t size_{0};
            std::size_t dropped_{0};
    };
};