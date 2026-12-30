/* Savegames as files with the original's names in a folder, so that either program can go on with the other's. */
#ifndef DGATE_FRONTEND_SAVEFOLDER_H
#define DGATE_FRONTEND_SAVEFOLDER_H

#include <sys/stat.h>
#ifdef _MSC_VER
#include <sys/utime.h>
#define utimbuf _utimbuf
#define utime _utime
#else
#include <utime.h>
#endif
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#include "dgate/host.h"

class SaveFolder {
public:
	void set(const std::string &folder) { _folder = folder; }

	std::vector<int> list() const {
		std::vector<std::pair<long long, int>> found;
		for (int i = 0; i < DGate::Host::kMaxSaves; i++) {
			struct stat s;
			if (stat(file(i).c_str(), &s) == 0)
				found.push_back(std::make_pair(-(long long)s.st_mtime, i));
		}
		std::sort(found.begin(), found.end());
		std::vector<int> numbers;
		for (size_t i = 0; i < found.size(); i++)
			numbers.push_back(found[i].second);
		return numbers;
	}
	bool read(int number, Common::Bytes &data) const {
		std::ifstream in(file(number).c_str(), std::ios::binary);
		if (!in)
			return false;
		data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
		return true;
	}
	bool write(int number, const Common::Bytes &data) const {
		// The list is sorted by the time, which only counts seconds
		const std::vector<int> others = list();
		struct stat newest;
		const bool any = !others.empty() && stat(file(others[0]).c_str(), &newest) == 0;
		std::ofstream out(file(number).c_str(), std::ios::binary);
		if (!data.empty())
			out.write((const char *)&data[0], (std::streamsize)data.size());
		out.close();
		struct stat s;
		if (any && stat(file(number).c_str(), &s) == 0 && s.st_mtime <= newest.st_mtime) {
			utimbuf later;
			later.actime = later.modtime = newest.st_mtime + 1;
			utime(file(number).c_str(), &later);
		}
		return (bool)out;
	}
	void remove(int number) const { ::remove(file(number).c_str()); }

private:
	std::string file(int number) const {
		char name[24];
		snprintf(name, sizeof(name), "/DGATE%03d.SAV", number);
		return _folder + name;
	}
	std::string _folder;
};

#endif
