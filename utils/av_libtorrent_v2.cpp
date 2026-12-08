#include "av_libtorrent_v2.h"

#include <openssl/evp.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "av_log.h"

namespace fs = std::filesystem;

namespace {
	constexpr std::size_t kSha1Size = 20;
	constexpr std::size_t kReadBufferSize = 1024 * 1024;
	constexpr std::uint64_t kDefaultBlockSize = 16 * 1024;

	struct TorrentFile {
		fs::path absolute_path;
		std::vector<std::string> path;
		std::string sort_key;
		std::uint64_t size = 0;
	};

	using EvpMdCtx = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;

	fs::path from_utf8(const std::string& value) {
		return fs::u8path(value);
	}

	std::string to_utf8(const fs::path& value) {
		auto text = value.generic_u8string();
		return std::string(reinterpret_cast<const char*>(text.data()), text.size());
	}

	void append_string(std::string& output, std::string_view value) {
		output.append(std::to_string(value.size()));
		output.push_back(':');
		output.append(value.data(), value.size());
	}

	void append_integer(std::string& output, std::uint64_t value) {
		output.push_back('i');
		output.append(std::to_string(value));
		output.push_back('e');
	}

	std::uint64_t select_piece_length(std::uint64_t total_size) {
		// This table and selection logic match libtorrent 2.0.11.
		constexpr std::array<std::uint64_t, 10> size_table{
			2684355ULL,
			10737418ULL,
			42949673ULL,
			171798692ULL,
			687194767ULL,
			2748779069ULL,
			10995116278ULL,
			43980465111ULL,
			175921860444ULL,
			703687441777ULL,
		};

		std::size_t index = 0;
		for (const auto threshold : size_table) {
			if (threshold >= total_size) {
				break;
			}
			++index;
		}

		return kDefaultBlockSize << index;
	}

	std::vector<std::string> split_relative_path(const fs::path& relative_path) {
		std::vector<std::string> result;
		for (const auto& component : relative_path) {
			const auto text = to_utf8(component);
			if (!text.empty() && text != ".") {
				result.push_back(text);
			}
		}
		return result;
	}

	std::string make_sort_key(const std::vector<std::string>& path) {
		std::string result;
		for (const auto& component : path) {
			result.append(component);
			result.push_back('\0');
		}
		return result;
	}

	bool add_file(const fs::path& absolute_path, const fs::path& relative_path,
		std::vector<TorrentFile>& files, std::uint64_t& total_size) {
		std::error_code ec;
		const auto raw_size = fs::file_size(absolute_path, ec);
		if (ec) {
			loge("get file size failed, {}, {}", to_utf8(absolute_path), ec.message());
			return false;
		}
		if (raw_size > static_cast<std::uintmax_t>(std::numeric_limits<std::int64_t>::max())
			|| total_size > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) - raw_size) {
			loge("torrent content is too large, {}", to_utf8(absolute_path));
			return false;
		}

		TorrentFile file;
		file.absolute_path = absolute_path;
		file.path = split_relative_path(relative_path);
		if (file.path.empty()) {
			loge("invalid relative path, {}", to_utf8(relative_path));
			return false;
		}
		file.sort_key = make_sort_key(file.path);
		file.size = static_cast<std::uint64_t>(raw_size);
		total_size += file.size;
		files.push_back(std::move(file));
		return true;
	}

	bool collect_files(const fs::path& input, bool& multi_file, std::string& root_name,
		std::vector<TorrentFile>& files, std::uint64_t& total_size) {
		std::error_code ec;
		auto absolute_input = fs::absolute(input, ec);
		if (ec) {
			loge("resolve input path failed, {}, {}", to_utf8(input), ec.message());
			return false;
		}
		absolute_input = absolute_input.lexically_normal();

		const auto input_status = fs::symlink_status(absolute_input, ec);
		if (ec || !fs::exists(input_status)) {
			loge("input path does not exist, {}", to_utf8(absolute_input));
			return false;
		}
		if (fs::is_symlink(input_status)) {
			loge("symbolic link input is not supported, {}", to_utf8(absolute_input));
			return false;
		}

		root_name = to_utf8(absolute_input.filename());
		if (root_name.empty()) {
			loge("input path has no torrent name, {}", to_utf8(absolute_input));
			return false;
		}

		if (fs::is_regular_file(input_status)) {
			multi_file = false;
			return add_file(absolute_input, absolute_input.filename(), files, total_size);
		}
		if (!fs::is_directory(input_status)) {
			loge("input path is not a regular file or directory, {}", to_utf8(absolute_input));
			return false;
		}

		multi_file = true;
		fs::recursive_directory_iterator iterator(absolute_input, fs::directory_options::none, ec);
		const fs::recursive_directory_iterator end;
		if (ec) {
			loge("open input directory failed, {}, {}", to_utf8(absolute_input), ec.message());
			return false;
		}

		while (iterator != end) {
			const auto path = iterator->path();
			const auto status = iterator->symlink_status(ec);
			if (ec) {
				loge("read directory entry failed, {}, {}", to_utf8(path), ec.message());
				return false;
			}

			if (fs::is_symlink(status)) {
				if (fs::is_directory(iterator->status(ec)) && !ec) {
					iterator.disable_recursion_pending();
				}
				ec.clear();
			}
			else if (fs::is_regular_file(status)) {
				const auto relative_path = path.lexically_relative(absolute_input);
				if (!add_file(path, relative_path, files, total_size)) {
					return false;
				}
			}

			iterator.increment(ec);
			if (ec) {
				loge("iterate input directory failed, {}, {}", to_utf8(absolute_input), ec.message());
				return false;
			}
		}

		std::sort(files.begin(), files.end(), [](const TorrentFile& left, const TorrentFile& right) {
			return left.sort_key < right.sort_key;
		});
		return true;
	}

	bool initialize_sha1(EVP_MD_CTX* context) {
		return EVP_DigestInit_ex(context, EVP_sha1(), nullptr) == 1;
	}

	bool hash_files(const std::vector<TorrentFile>& files, std::uint64_t piece_length,
		std::string& pieces) {
		EvpMdCtx context(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
		if (!context || !initialize_sha1(context.get())) {
			loge("initialize SHA-1 failed");
			return false;
		}

		std::vector<char> buffer(kReadBufferSize);
		std::uint64_t bytes_in_piece = 0;

		for (const auto& file : files) {
			std::ifstream input(file.absolute_path, std::ios::binary);
			if (!input) {
				loge("open input file failed, {}", to_utf8(file.absolute_path));
				return false;
			}

			std::uint64_t remaining = file.size;
			while (remaining > 0) {
				const auto request_size = static_cast<std::streamsize>(
					std::min<std::uint64_t>(remaining, buffer.size()));
				input.read(buffer.data(), request_size);
				const auto bytes_read = input.gcount();
				if (bytes_read != request_size) {
					loge("read input file failed or file size changed, {}", to_utf8(file.absolute_path));
					return false;
				}

				std::size_t offset = 0;
				while (offset < static_cast<std::size_t>(bytes_read)) {
					const auto available = static_cast<std::uint64_t>(bytes_read) - offset;
					const auto bytes_to_hash = std::min(available, piece_length - bytes_in_piece);
					if (EVP_DigestUpdate(context.get(), buffer.data() + offset,
						static_cast<std::size_t>(bytes_to_hash)) != 1) {
						loge("update SHA-1 failed, {}", to_utf8(file.absolute_path));
						return false;
					}

					offset += static_cast<std::size_t>(bytes_to_hash);
					bytes_in_piece += bytes_to_hash;
					if (bytes_in_piece == piece_length) {
						std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
						unsigned int digest_size = 0;
						if (EVP_DigestFinal_ex(context.get(), digest.data(), &digest_size) != 1
							|| digest_size != kSha1Size) {
							loge("finalize SHA-1 failed");
							return false;
						}
						pieces.append(reinterpret_cast<const char*>(digest.data()), digest_size);
						bytes_in_piece = 0;
						if (!initialize_sha1(context.get())) {
							loge("reset SHA-1 failed");
							return false;
						}
					}
				}

				remaining -= static_cast<std::uint64_t>(bytes_read);
			}

			std::error_code size_error;
			const auto current_size = fs::file_size(file.absolute_path, size_error);
			if (size_error || current_size != file.size) {
				loge("input file size changed while hashing, {}", to_utf8(file.absolute_path));
				return false;
			}
		}

		if (bytes_in_piece > 0) {
			std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
			unsigned int digest_size = 0;
			if (EVP_DigestFinal_ex(context.get(), digest.data(), &digest_size) != 1
				|| digest_size != kSha1Size) {
				loge("finalize last SHA-1 failed");
				return false;
			}
			pieces.append(reinterpret_cast<const char*>(digest.data()), digest_size);
		}

		return true;
	}

	void append_path(std::string& output, const std::vector<std::string>& path) {
		output.push_back('l');
		for (const auto& component : path) {
			append_string(output, component);
		}
		output.push_back('e');
	}

	std::string encode_info(bool multi_file, const std::string& root_name,
		const std::vector<TorrentFile>& files, std::uint64_t piece_length,
		const std::string& pieces) {
		std::string output;
		output.reserve(pieces.size() + files.size() * 64 + root_name.size() + 128);
		output.push_back('d');

		if (multi_file) {
			append_string(output, "files");
			output.push_back('l');
			for (const auto& file : files) {
				output.push_back('d');
				append_string(output, "length");
				append_integer(output, file.size);
				append_string(output, "path");
				append_path(output, file.path);
				output.push_back('e');
			}
			output.push_back('e');
		}
		else {
			append_string(output, "length");
			append_integer(output, files.front().size);
		}

		append_string(output, "name");
		append_string(output, root_name);
		append_string(output, "piece length");
		append_integer(output, piece_length);
		append_string(output, "pieces");
		append_string(output, pieces);
		output.push_back('e');
		return output;
	}

	std::string encode_torrent(const std::string& info) {
		std::string output;
		output.reserve(info.size() + 96);
		output.push_back('d');
		append_string(output, "created by");
		append_string(output, "PT TOOL 1.0");
		append_string(output, "creation date");
		const auto now = std::chrono::system_clock::now().time_since_epoch();
		const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now).count();
		append_integer(output, static_cast<std::uint64_t>(seconds));
		append_string(output, "info");
		output.append(info);
		output.push_back('e');
		return output;
	}
}

namespace av {
	namespace libtorrent_v2 {
		bool create_torrent(const std::string& in, const std::string& out_file) {
			try {
				bool multi_file = false;
				std::string root_name;
				std::vector<TorrentFile> files;
				std::uint64_t total_size = 0;
				if (!collect_files(from_utf8(in), multi_file, root_name, files, total_size)) {
					return false;
				}
				if (files.empty() || total_size == 0) {
					loge("input contains no non-empty torrent data, {}", in);
					return false;
				}

				const auto piece_length = select_piece_length(total_size);
				std::string pieces;
				const auto piece_count = (total_size + piece_length - 1) / piece_length;
				if (piece_count > std::numeric_limits<std::size_t>::max() / kSha1Size) {
					loge("torrent has too many pieces, {}", in);
					return false;
				}
				pieces.reserve(static_cast<std::size_t>(piece_count * kSha1Size));
				if (!hash_files(files, piece_length, pieces)) {
					return false;
				}

				const auto info = encode_info(multi_file, root_name, files, piece_length, pieces);
				const auto torrent = encode_torrent(info);
				std::ofstream output(from_utf8(out_file), std::ios::binary | std::ios::trunc);
				if (!output) {
					loge("open torrent output failed, {}", out_file);
					return false;
				}
				output.write(torrent.data(), static_cast<std::streamsize>(torrent.size()));
				output.close();
				if (!output) {
					loge("write torrent output failed, {}", out_file);
					return false;
				}

				return true;
			}
			catch (const std::exception& error) {
				loge("create v1 torrent failed, {}, {}", in, error.what());
				return false;
			}
		}
	}
}
