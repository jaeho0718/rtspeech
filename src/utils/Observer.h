#ifndef OBSERVER_H
#define OBSERVER_H

#include <vector>
#include <memory>
#include <algorithm>
#include <mutex>

namespace rtspeech {

/**
 * @brief Observer 인터페이스 (템플릿)
 * @tparam EventType 이벤트 데이터 타입
 */
template<typename EventType>
class IObserver {
public:
    virtual ~IObserver() = default;

    /**
     * @brief 이벤트 업데이트 핸들러
     * @param event 발생한 이벤트 데이터
     */
    virtual void onUpdate(const EventType& event) = 0;
};

/**
 * @brief Observable 클래스 (Subject)
 * @tparam EventType 이벤트 데이터 타입
 */
template<typename EventType>
class Observable {
private:
    mutable std::mutex observersMutex;
    std::vector<std::weak_ptr<IObserver<EventType>>> observers;

    /**
     * @brief 만료된 weak_ptr 제거
     */
    void cleanupExpiredObservers() {
        std::lock_guard<std::mutex> lock(observersMutex);
        observers.erase(
            std::remove_if(observers.begin(), observers.end(),
                [](const std::weak_ptr<IObserver<EventType>>& obs) {
                    return obs.expired();
                }),
            observers.end()
        );
    }

public:
    /**
     * @brief Observer 등록
     * @param observer 등록할 Observer
     */
    void attach(std::shared_ptr<IObserver<EventType>> observer) {
        std::lock_guard<std::mutex> lock(observersMutex);
        observers.push_back(observer);
    }

    /**
     * @brief Observer 제거
     * @param observer 제거할 Observer
     */
    void detach(std::shared_ptr<IObserver<EventType>> observer) {
        std::lock_guard<std::mutex> lock(observersMutex);
        observers.erase(
            std::remove_if(observers.begin(), observers.end(),
                [&observer](const std::weak_ptr<IObserver<EventType>>& obs) {
                    auto locked = obs.lock();
                    return locked && locked == observer;
                }),
            observers.end()
        );
    }

    /**
     * @brief 모든 Observer에게 이벤트 알림
     * @param event 전달할 이벤트
     */
    void notify(const EventType& event) {
        cleanupExpiredObservers();

        std::vector<std::shared_ptr<IObserver<EventType>>> activeObservers;
        {
            std::lock_guard<std::mutex> lock(observersMutex);
            for (const auto& weakObs : observers) {
                if (auto obs = weakObs.lock()) {
                    activeObservers.push_back(obs);
                }
            }
        }

        for (auto& obs : activeObservers) {
            obs->onUpdate(event);
        }
    }

    /**
     * @brief 등록된 Observer 수 반환
     * @return Observer 수
     */
    size_t getObserverCount() const {
        std::lock_guard<std::mutex> lock(observersMutex);
        return std::count_if(observers.begin(), observers.end(),
            [](const std::weak_ptr<IObserver<EventType>>& obs) {
                return !obs.expired();
            });
    }
};

} // namespace rtspeech

#endif // OBSERVER_H