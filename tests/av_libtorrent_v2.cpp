#define TORRENT_NO_DEPRECATE
#ifdef _DEBUG
#define TORRENT_USE_ASSERTS 1
#endif
#define TORRENT_USE_OPENSSL
#define TORRENT_USE_LIBCRYPTO
#define TORRENT_SSL_PEERS
#define OPENSSL_NO_SSL2

#include "gtest/gtest.h"

#include <libtorrent/error_code.hpp>
#include <libtorrent/torrent_info.hpp>
#include <openssl/evp.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "av_libtorrent_v2.h"

namespace fs = std::filesystem;
namespace lt = libtorrent;

namespace {
	class TemporaryDirectory {
	public:
		TemporaryDirectory() {
			const auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
			path_ = fs::temp_directory_path() / ("pt-tool-torrent-v2-" + std::to_string(now));
			fs::create_directories(path_);
		}

		~TemporaryDirectory() {
			std::error_code ec;
			fs::remove_all(path_, ec);
		}

		const fs::path& path() const {
			return path_;
		}

	private:
		fs::path path_;
	};

	std::string to_utf8(const fs::path& value) {
		auto text = value.generic_u8string();
		return std::string(reinterpret_cast<const char*>(text.data()), text.size());
	}

	void write_file(const fs::path& path, std::string_view content) {
		fs::create_directories(path.parent_path());
		std::ofstream output(path, std::ios::binary | std::ios::trunc);
		ASSERT_TRUE(output);
		output.write(content.data(), static_cast<std::streamsize>(content.size()));
		ASSERT_TRUE(output.good());
	}

	std::array<unsigned char, 20> sha1(std::string_view content) {
		std::array<unsigned char, 20> result{};
		std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(
			EVP_MD_CTX_new(), &EVP_MD_CTX_free);
		EXPECT_TRUE(context != nullptr);
		EXPECT_EQ(EVP_DigestInit_ex(context.get(), EVP_sha1(), nullptr), 1);
		EXPECT_EQ(EVP_DigestUpdate(context.get(), content.data(), content.size()), 1);
		unsigned int size = 0;
		EXPECT_EQ(EVP_DigestFinal_ex(context.get(), result.data(), &size), 1);
		EXPECT_EQ(size, result.size());
		return result;
	}

	lt::torrent_info load_torrent(const fs::path& path) {
		lt::error_code error;
		lt::torrent_info torrent(to_utf8(path), error);
		EXPECT_FALSE(error) << error.message();
		return torrent;
	}
}

TEST(LibtorrentV2Test, CreatesSingleFileV1Torrent) {
	TemporaryDirectory temporary_directory;
	const auto input = temporary_directory.path() / "sample.bin";
	const auto output = temporary_directory.path() / "sample.torrent";
	write_file(input, "abc");

	ASSERT_TRUE(av::libtorrent_v2::create_torrent(to_utf8(input), to_utf8(output)));
	const auto torrent = load_torrent(output);

	EXPECT_TRUE(torrent.info_hashes().has_v1());
	EXPECT_FALSE(torrent.info_hashes().has_v2());
	EXPECT_EQ(torrent.name(), "sample.bin");
	EXPECT_EQ(torrent.total_size(), 3);
	EXPECT_EQ(torrent.piece_length(), 16 * 1024);
	ASSERT_EQ(torrent.num_pieces(), 1);
	const auto expected = sha1("abc");
	const auto actual = torrent.hash_for_piece(lt::piece_index_t(0));
	EXPECT_TRUE(std::equal(expected.begin(), expected.end(),
		reinterpret_cast<const unsigned char*>(actual.data())));
}

TEST(LibtorrentV2Test, CreatesDeterministicMultiFileTorrentAcrossPieceBoundary) {
	TemporaryDirectory temporary_directory;
	const auto input = temporary_directory.path() / fs::u8path("中文目录");
	const auto first = input / "a.bin";
	const auto second = input / fs::u8path("子目录") / "b.bin";
	const auto empty = input / "empty.txt";
	const auto output1 = temporary_directory.path() / "first.torrent";
	const auto output2 = temporary_directory.path() / "second.torrent";
	const std::string first_content(10000, 'A');
	const std::string second_content(10000, 'B');
	write_file(first, first_content);
	write_file(second, second_content);
	write_file(empty, "");

	ASSERT_TRUE(av::libtorrent_v2::create_torrent(to_utf8(input), to_utf8(output1)));
	ASSERT_TRUE(av::libtorrent_v2::create_torrent(to_utf8(input), to_utf8(output2)));
	const auto torrent1 = load_torrent(output1);
	const auto torrent2 = load_torrent(output2);

	EXPECT_TRUE(torrent1.info_hashes().has_v1());
	EXPECT_FALSE(torrent1.info_hashes().has_v2());
	EXPECT_EQ(torrent1.info_hashes().v1, torrent2.info_hashes().v1);
	EXPECT_EQ(torrent1.total_size(), 20000);
	EXPECT_EQ(torrent1.piece_length(), 16 * 1024);
	EXPECT_EQ(torrent1.num_pieces(), 2);
	EXPECT_EQ(torrent1.num_files(), 3);

	std::string combined = first_content;
	combined.append(second_content);
	const auto expected_first = sha1(std::string_view(combined).substr(0, 16 * 1024));
	const auto expected_second = sha1(std::string_view(combined).substr(16 * 1024));
	const auto actual_first = torrent1.hash_for_piece(lt::piece_index_t(0));
	const auto actual_second = torrent1.hash_for_piece(lt::piece_index_t(1));
	EXPECT_TRUE(std::equal(expected_first.begin(), expected_first.end(),
		reinterpret_cast<const unsigned char*>(actual_first.data())));
	EXPECT_TRUE(std::equal(expected_second.begin(), expected_second.end(),
		reinterpret_cast<const unsigned char*>(actual_second.data())));
}

TEST(LibtorrentV2Test, UsesLibtorrentCompatibleAutomaticPieceLength) {
	TemporaryDirectory temporary_directory;
	const auto input = temporary_directory.path() / "piece-size.bin";
	const auto output = temporary_directory.path() / "piece-size.torrent";
	const std::string content(2684356, 'X');
	write_file(input, content);

	ASSERT_TRUE(av::libtorrent_v2::create_torrent(to_utf8(input), to_utf8(output)));
	const auto torrent = load_torrent(output);

	EXPECT_EQ(torrent.total_size(), content.size());
	EXPECT_EQ(torrent.piece_length(), 32 * 1024);
}

TEST(LibtorrentV2Test, RejectsInvalidInputAndOutput) {
	TemporaryDirectory temporary_directory;
	const auto missing = temporary_directory.path() / "missing";
	const auto empty_directory = temporary_directory.path() / "empty";
	const auto input = temporary_directory.path() / "input.bin";
	fs::create_directories(empty_directory);
	write_file(input, "content");

	EXPECT_FALSE(av::libtorrent_v2::create_torrent(
		to_utf8(missing), to_utf8(temporary_directory.path() / "missing.torrent")));
	EXPECT_FALSE(av::libtorrent_v2::create_torrent(
		to_utf8(empty_directory), to_utf8(temporary_directory.path() / "empty.torrent")));
	EXPECT_FALSE(av::libtorrent_v2::create_torrent(
		to_utf8(input), to_utf8(temporary_directory.path())));
}
