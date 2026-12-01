#ifndef TEST_DOWNLOAD_TIMER_SCHEDULER_H_
#define TEST_DOWNLOAD_TIMER_SCHEDULER_H_

#include <chrono>
#include <condition_variable>
#include <functional>
#include <iostream>
#include <map>
#include <mutex>
#include <thread>

class DownloadTimerScheduler {
public:
	using Clock = std::chrono::steady_clock;   // 用 steady_clock，不受系统时间调整影响
	using TimePoint = Clock::time_point;
	using Callback = std::function<void()>;

	DownloadTimerScheduler() = default;
	~DownloadTimerScheduler();

	void start();
	void stop();
	void run();
	//
	void wakeup();

	// 在绝对时间点触发
	void scheduleAt(TimePoint tp, Callback cb);
	// 延迟一段时间后触发
	void scheduleAfter(std::chrono::milliseconds delay, Callback cb);

private:
	std::multimap<TimePoint, Callback> tasks_;   // 按时间有序，允许同时间戳多任务
	std::mutex mtx_;
	std::condition_variable cv_;
	std::thread worker_;
	bool running_ = false;
};

#endif
