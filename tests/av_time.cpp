#include "gtest/gtest.h"

#include <chrono>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "av_time.h"

namespace {
	constexpr std::chrono::hours kUtc8Offset{8};

	std::string format_utc8(std::chrono::sys_seconds utc_time) {
		const auto local_time = utc_time + kUtc8Offset;
		const auto local_day = std::chrono::floor<std::chrono::days>(local_time);
		const std::chrono::year_month_day date{local_day};
		const std::chrono::hh_mm_ss time_of_day{local_time - local_day};

		std::ostringstream output;
		output << std::setfill('0')
			<< std::setw(4) << static_cast<int>(date.year()) << '-'
			<< std::setw(2) << static_cast<unsigned int>(date.month()) << '-'
			<< std::setw(2) << static_cast<unsigned int>(date.day()) << ' '
			<< std::setw(2) << time_of_day.hours().count() << ':'
			<< std::setw(2) << time_of_day.minutes().count() << ':'
			<< std::setw(2) << time_of_day.seconds().count();
		return output.str();
	}
}

TEST(AVTimeTest, CalculatesDifferenceUsingFixedUtc8) {
	const auto current_time = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
	constexpr auto expected_difference = std::chrono::hours{25} + std::chrono::minutes{2} + std::chrono::seconds{3};
	const std::string timestamp = format_utc8(current_time - expected_difference);

	int64_t difference = 0;
	ASSERT_TRUE(av::time::diff_now(timestamp, difference));
	EXPECT_GE(difference, expected_difference.count());
	EXPECT_LE(difference, expected_difference.count() + 1);
}

TEST(AVTimeTest, AcceptsLeapDay) {
	int64_t difference = 0;
	EXPECT_TRUE(av::time::diff_now("2024-02-29 12:34:56", difference));
}

TEST(AVTimeTest, ReturnsNegativeDifferenceForFutureTime) {
	const auto current_time = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
	constexpr auto future_offset = std::chrono::hours{2};
	constexpr auto future_seconds = std::chrono::duration_cast<std::chrono::seconds>(future_offset).count();
	const std::string timestamp = format_utc8(current_time + future_offset);

	int64_t difference = 0;
	ASSERT_TRUE(av::time::diff_now(timestamp, difference));
	EXPECT_GE(difference, -future_seconds);
	EXPECT_LE(difference, -future_seconds + 1);
}

TEST(AVTimeTest, RejectsInvalidTimestampsAndClearsOutput) {
	const std::vector<std::string> invalid_timestamps{
		"",
		"2026/01/05 03:11:00",
		"2026-01-05T03:11:00",
		"2026-01-05 03:11:00.000",
		"0000-01-01 00:00:00",
		"2026-13-01 00:00:00",
		"2023-02-29 00:00:00",
		"2026-01-32 00:00:00",
		"2026-01-01 24:00:00",
		"2026-01-01 00:60:00",
		"2026-01-01 00:00:60",
		"2026-01-aa 00:00:00"
	};

	for (const auto& timestamp : invalid_timestamps) {
		int64_t difference = 123;
		EXPECT_FALSE(av::time::diff_now(timestamp, difference)) << timestamp;
		EXPECT_EQ(difference, 0) << timestamp;
	}
}
