#include <charconv>
#include <chrono>
#include <sstream>
#include <string_view>
#include <system_error>

#include "av_time.h"

namespace {
	constexpr std::chrono::hours kUtc8Offset{8};

	bool parse_number(std::string_view value, std::size_t offset, std::size_t length, int& result) {
		const char* first = value.data() + offset;
		const char* last = first + length;
		const auto [ptr, error] = std::from_chars(first, last, result);
		return error == std::errc{} && ptr == last;
	}

	bool parse_utc8_time(std::string_view value, std::chrono::sys_seconds& result) {
		if (value.size() != 19 ||
			value[4] != '-' || value[7] != '-' || value[10] != ' ' ||
			value[13] != ':' || value[16] != ':') {
			return false;
		}

		int year_value = 0;
		int month_value = 0;
		int day_value = 0;
		int hour_value = 0;
		int minute_value = 0;
		int second_value = 0;
		if (!parse_number(value, 0, 4, year_value) ||
			!parse_number(value, 5, 2, month_value) ||
			!parse_number(value, 8, 2, day_value) ||
			!parse_number(value, 11, 2, hour_value) ||
			!parse_number(value, 14, 2, minute_value) ||
			!parse_number(value, 17, 2, second_value)) {
			return false;
		}

		if (year_value < 1 || hour_value < 0 || hour_value > 23 ||
			minute_value < 0 || minute_value > 59 ||
			second_value < 0 || second_value > 59) {
			return false;
		}

		const std::chrono::year_month_day date{
			std::chrono::year{year_value},
			std::chrono::month{static_cast<unsigned int>(month_value)},
			std::chrono::day{static_cast<unsigned int>(day_value)}
		};
		if (!date.ok()) {
			return false;
		}

		result = std::chrono::sys_days{date}
			+ std::chrono::hours{hour_value}
			+ std::chrono::minutes{minute_value}
			+ std::chrono::seconds{second_value}
			- kUtc8Offset;
		return true;
	}
}

namespace av {
	namespace time {

		std::chrono::system_clock::time_point now() {
			return std::chrono::system_clock::now();
		}

		int64_t seconds() {
			auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now().time_since_epoch());
			return seconds.count();
		}

		int64_t milliseconds() {
			auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(now().time_since_epoch());
			return milliseconds.count();
		}

		int64_t microseconds() {
			auto microseconds = std::chrono::duration_cast<std::chrono::microseconds>(now().time_since_epoch());
			return microseconds.count();
		}

		bool diff_now(const std::string& date_time, int64_t& seconds) {
			seconds = 0;
			std::chrono::sys_seconds past_time;
			if (!parse_utc8_time(date_time, past_time)) {
				return false;
			}

			const auto current_time = std::chrono::floor<std::chrono::seconds>(now());
			seconds = std::chrono::duration_cast<std::chrono::seconds>(current_time - past_time).count();
			return true;
		}

		std::string formatSeconds(int64_t totalSeconds) {
			bool negative = totalSeconds < 0;

			// 用无符号运算，避免 -LLONG_MIN 的未定义行为
			unsigned long long s = negative
				? 0ULL - static_cast<unsigned long long>(totalSeconds)
				: static_cast<unsigned long long>(totalSeconds);

			unsigned long long days = s / 86400;  s %= 86400;
			unsigned long long hours = s / 3600;   s %= 3600;
			unsigned long long minutes = s / 60;
			unsigned long long seconds = s % 60;

			std::ostringstream oss;
			if (negative) oss << '-';

			bool printed = false;
			if (days) { oss << days << " Day ";  printed = true; }
			if (hours) { oss << hours << " Hour "; printed = true; }
			if (minutes) { oss << minutes << " Minute ";   printed = true; }
			if (seconds || !printed) oss << seconds << " Second ";

			return oss.str();
		}
	}
}
