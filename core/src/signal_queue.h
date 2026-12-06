#pragma once

#include <functional>
#include <mutex>
#include <queue>
#include <tuple>
#include <type_traits>
#include <vector>

namespace core {

    template<typename... Args>
    class SignalQueue
    {
    public:
        using SlotType = std::function<void(Args...)>;
        using EventType = std::tuple<std::decay_t<Args>...>;

        class Connection
        {
            friend class SignalQueue;
            SignalQueue* signal;
            size_t index;
            Connection(SignalQueue* sig, size_t i) : signal(sig), index(i) {}
        public:
            Connection() : signal(nullptr), index(0) {}
            void disconnect() {
                if(signal) {
                    signal->disconnect(index);
                }
                signal = nullptr;
            }
        };

        Connection connect(SlotType slot) {
            std::lock_guard<std::mutex> lock(mtx);
            slots.emplace_back(std::move(slot));
            return Connection(this, slots.size() - 1);
        }

        // Thread-safe: just enqueues the event
        void emit(Args... args) {
            std::lock_guard<std::mutex> lock(mtx);
            eventQueue.push(EventType(args...));
        }

        // Call on main/logic thread: invokes slots for all queued events
        void process() {
            std::queue<EventType> localQueue;
            {
                std::lock_guard<std::mutex> lock(mtx);
                if (eventQueue.empty())
                    return; // Called every frame for every sprite; skip the work when idle.
                localQueue.swap(eventQueue); // Efficiently grab all queued events
            }

            while (!localQueue.empty()) {
                auto& event = localQueue.front();
                callSlots(event, std::index_sequence_for<Args...>{});
                localQueue.pop();
            }
        }

        void clear() {
            std::lock_guard<std::mutex> lock(mtx);
            slots.clear();
            while(!eventQueue.empty()) {
                eventQueue.pop();
            }
        }

    private:
        std::vector<SlotType> slots;
        std::queue<EventType> eventQueue;
        std::mutex mtx;

        template<std::size_t... Is>
        void callSlots(EventType& event, std::index_sequence<Is...>) {
            std::vector<SlotType> snapshot;
            {
                std::lock_guard<std::mutex> lock(mtx);
                snapshot = slots;
            }
            for (auto& slot : snapshot) {
                if (slot)
                    slot(std::get<Is>(event)...);
            }
        }

        void disconnect(size_t idx) {
            std::lock_guard<std::mutex> lock(mtx);
            if (idx < slots.size()) {
                slots[idx] = nullptr; // Mark slot as disconnected
            }
        }
    };

} // namespace core