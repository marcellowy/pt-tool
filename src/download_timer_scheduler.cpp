#include "download_timer_scheduler.h"

DownloadTimerScheduler::~DownloadTimerScheduler() { stop(); }

void DownloadTimerScheduler::start() {
	std::lock_guard<std::mutex> lk(mtx_);
	if (running_) return;
	running_ = true;
	worker_ = std::thread([this] { run(); });
}

void DownloadTimerScheduler::stop() {
	{
		std::lock_guard<std::mutex> lk(mtx_);
		if (!running_) return;
		running_ = false;
	}
	cv_.notify_all();
	if (worker_.joinable()) worker_.join();
}

// 在绝对时间点触发
void DownloadTimerScheduler::scheduleAt(TimePoint tp, Callback cb) {
	{
		std::lock_guard<std::mutex> lk(mtx_);
		tasks_.emplace(tp, std::move(cb));   // multimap 天然按 key 排序
	}
	cv_.notify_all();                        // 可能新任务比当前最早任务还早，唤醒重排
}

// 延迟一段时间后触发
void DownloadTimerScheduler::scheduleAfter(std::chrono::milliseconds delay, Callback cb) {
	scheduleAt(Clock::now() + delay, std::move(cb));
}

void DownloadTimerScheduler::run() {
	std::unique_lock<std::mutex> lk(mtx_);
	while (running_) {
		if (tasks_.empty()) {
			cv_.wait(lk);
			continue;
		}
		auto it = tasks_.begin();      // 最早到期的任务
		TimePoint next = it->first;

		if (Clock::now() < next) {
			// 等到最早任务到期，或被新任务唤醒
			cv_.wait_until(lk, next);
			continue;
		}

		// 已到期，取出并解锁后执行（回调里可能再次 schedule，不能持锁）
		Callback cb = std::move(it->second);
		tasks_.erase(it);
		lk.unlock();
		try {
			cb();
		}
		catch (...) {
			// 防止回调异常导致工作线程退出
		}
		lk.lock();
	}
}

void DownloadTimerScheduler::wakeup() { 
	cv_.notify_all();
}
