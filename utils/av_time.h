#ifndef AV_TIME_H_
#define AV_TIME_H_

#include <chrono>
#include <cstdint>
#include <string>

namespace av {
	namespace time {
		std::chrono::system_clock::time_point now();

		int64_t seconds();

		int64_t milliseconds();

		int64_t microseconds();

		// 使用固定 UTC+8 时区, 计算时间过去了多少秒
		// 时间格式: %Y-%m-%d %H:%M:%S
		bool diff_now(const std::string& date_time, int64_t& seconds);

		// 格式化秒数为可读的时间字符串
		std::string formatSeconds(int64_t total_seconds);
			
	}
}


#endif
