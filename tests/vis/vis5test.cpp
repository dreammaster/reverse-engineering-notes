#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "TComposedFileManager.h"
#include "TMemoryBuffer.h"
#include "baselib/composedfile.h"
#include "baselib/file.h"
#include "baselib/memfile.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static void put32(std::vector<unsigned char> &out, unsigned int value) {
	out.push_back((unsigned char)(value >> 24));
	out.push_back((unsigned char)(value >> 16));
	out.push_back((unsigned char)(value >> 8));
	out.push_back((unsigned char)value);
}

// The VIS5 container of engine 5.3 (/VERSIONS.md "Engine 5.3.x"): a small one is made here (the directory encrypted with the player's
// password) and read back with the reader of TComposedFile, which finds the entries by the hash of their paths. With the file of the
// environment variable VIS5_FILE (Not Another Weekend's naw.vis, or Nine Noir Lives') the real directory is read too.
int main() {
	setvbuf(stdout, nullptr, _IONBF, 0);
	wxLog::loglevel = 2;

	// the hash of a path (made with the same arithmetic in Python for the names of the project of Not Another Weekend)
	CHECK(TComposedFile::HashName(L"Interface/Notemap/Notemap_2024_JANUARY.webp") == 0xf53c52c9u);
	CHECK(TComposedFile::HashName(L"Assets/Movies/Animation_TB_Saturday Morning.mkv") == 0xb1ec61e3u);
	CHECK(TComposedFile::HashName(L"a/b") == 0x63f4a887u);
	CHECK(TComposedFile::HashName(L"a\\b") == 0x63f4a887u);
	CHECK(TComposedFile::HashName(L"") == 0u);

	const wxString password(L"AGAME4VISPL4");
	const wchar_t *names[] = {L"Assets/one.webp", L"Interface/Notemap/Notemap_2024_JANUARY.webp", L"a/b", L"Sounds/two.ogg", L"z"};
	const int count = 5;
	const std::string contents[] = {"first file", "RIFF....WEBPsecond", "third", std::string(5000, 'x'), "end"};

	// the entries sorted by hash, as the directory has them; the data after the directory, absolute offsets
	std::vector<int> order(count);

	for (int i = 0; i < count; i++)
		order[i] = i;
	std::sort(order.begin(), order.end(), [&](int a, int b) { return TComposedFile::HashName(names[a]) < TComposedFile::HashName(names[b]); });

	const unsigned int directory = 8 + count * 20 + 6;
	std::vector<unsigned int> offsets(count);
	unsigned int at = directory;

	for (int i = 0; i < count; i++) {
		offsets[i] = at;
		at += (unsigned int)contents[i].size();
	}

	std::vector<unsigned char> plain = {'H', 'D', 'R'};

	for (int k = 0; k < count; k++)
		put32(plain, TComposedFile::HashName(names[order[k]]));
	for (int k = 0; k < count; k++) {
		int i = order[k];

		put32(plain, 1);   // the container
		put32(plain, offsets[i]);
		put32(plain, (unsigned int)contents[i].size());
		put32(plain, i == 1 ? 8 : 0);   // the flags
	}
	plain.push_back('E');
	plain.push_back('N');
	plain.push_back('D');

	TMemoryBuffer table;

	table.AppendData(plain.data(), plain.size());
	CHECK(table.Encrypt(password, nullptr, 0));

	{
		std::vector<unsigned char> file = {'V', 'I', 'S', '5'};

		put32(file, (unsigned int)count);
		file.insert(file.end(), table.GetData(), table.GetData() + table.GetLen());
		CHECK(file.size() == directory);

		for (int i = 0; i < count; i++)
			file.insert(file.end(), contents[i].begin(), contents[i].end());

		FILE *stream = std::fopen("vis5.dat", "wb");

		std::fwrite(file.data(), 1, file.size(), stream);
		std::fclose(stream);
	}

	CHECK(TComposedFileManager::IsComposedFile(wxFileName(L"vis5.dat")));

	TComposedFile composed;

	CHECK(composed.Init(wxFileName(L"vis5.dat"), password, -1));
	CHECK(composed.IsVis5());
	CHECK(composed.GetNumberOfEntries() == count);
	CHECK((int)composed.GetHashes().size() == count);
	CHECK(std::is_sorted(composed.GetHashes().begin(), composed.GetHashes().end()));

	for (int i = 0; i < count; i++) {
		int found = composed.FindEntry(names[i]);

		CHECK(found >= 0);

		if (found < 0)
			continue;

		const SEntryInfo *entry = composed.GetEntry(found);

		CHECK(entry->container == 1);
		CHECK(entry->containerOffset == offsets[i]);
		CHECK(entry->byteSize == (long long)contents[i].size());
		CHECK(entry->contentFlags == (i == 1 ? 8 : 0));

		TMemoryFile memory;

		CHECK(composed.GetMemoryFile(memory, wxFileName(names[i]), found));
		CHECK((size_t)memory.GetSize() == contents[i].size() && std::memcmp(memory.GetBuffer(), contents[i].data(), contents[i].size()) == 0);

		TFile file;

		CHECK(composed.Open(file, wxFileName(names[i]), found));

		std::vector<unsigned char> bytes(contents[i].size());

		CHECK(file.ReadMem(bytes.data(), (unsigned long)bytes.size()) == bytes.size());
		CHECK(std::memcmp(bytes.data(), contents[i].data(), bytes.size()) == 0);
	}

	CHECK(composed.FindEntry(L"not/there.webp") == -1);

	// another password does not read the directory
	TComposedFile wrong;

	CHECK(!wrong.Init(wxFileName(L"vis5.dat"), wxString(L"WRONG"), -1));

	// the real thing
	const char *real = std::getenv("VIS5_FILE");

	if (real) {
		TComposedFile big;
		std::string path(real);

		CHECK(big.Init(wxFileName(std::wstring(path.begin(), path.end())), password, -1));
		CHECK(big.IsVis5());
		printf("%s: %d entries\n", real, big.GetNumberOfEntries());
		CHECK(big.GetNumberOfEntries() > 1000);
		CHECK(std::is_sorted(big.GetHashes().begin(), big.GetHashes().end()));

		// (Weekend: the title screen's image is in it; the offsets lie in the file)
		int found = big.FindEntry(L"Interface/Notemap/Notemap_2024_JANUARY.webp");

		if (found >= 0) {
			TMemoryFile memory;

			CHECK(big.GetMemoryFile(memory, wxFileName(L"x.webp"), found));
			CHECK(memory.GetSize() > 12 && std::memcmp(memory.GetBuffer(), "RIFF", 4) == 0 && std::memcmp(memory.GetBuffer() + 8, "WEBP", 4) == 0);
			printf("Notemap_2024_JANUARY.webp: %ld bytes\n", (long)memory.GetSize());
		}
	}

	printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
