// The games that are known: included by detection.cpp only. A new game, or another release of one, is a line in kGameFiles
// (the size of its main archive and the MD5 of the first 5000 bytes: `head -c 5000 data.vis | md5sum`) and, for a new game, a
// line in kGameNames. The passwords come from the players' executables (tools/find_vis_password.py).
#pragma once

namespace Visionnaire {

using Shared::EngineVersion;

static const GameName kGameNames[] = {
	{"anna", "Anna's Quest"},
	{"chainsofsatinav", "The Dark Eye: Chains of Satinav"},
	{"deponia1", "Deponia 1"},
	{"deponia2", "Deponia 2: Chaos on Deponia"},
	{"deponia3", "Deponia 3: Goodbye Deponia"},
	{"deponia4", "Deponia 4: Deponia Doomsday"},
	{"dudebeer", "Dude, Where Is My Beer?"},
	{"harveysneweyes", "Edna & Harvey: Harvey's New Eyes"},
	{"nightoftherabbit", "The Night of the Rabbit"},
	{"ninenoirlives", "Nine Noir Lives"},
	{"notanotherweekend", "Not Another Weekend"},
	{"pillars1", "The Pillars of the Earth"},
	{"pillars2", "The Pillars of the Earth: Book 2"},
	{"whisperedworld", "The Whispered World"},
	{"whisperedworldse", "The Whispered World Special Edition"}
};

static const GameFile kGameFiles[] = {
	{"data.vis", "ad47005195ed11e418b30f7391e54dea", 26469327, "anna", EngineVersion::k503, "c6VjEfDsCywy2s"},
	{"data.vis", "19d8a115519c4447d8f1248a0e45f1c3", 67654968, "chainsofsatinav", EngineVersion::k503, "TRWqb2ogoAoXJ7"},
	// (the same file in the Windows and the Linux release)
	{"data.vis", "3ec6fc17a016a844c362147652d329cc", 81012812, "deponia1", EngineVersion::k501d2019, "ykgT6QsrRNv9XR"},
	{"data.vis", "1eab8196c3a5b5582bfcbe4026a87cdd", 55904517, "deponia2", EngineVersion::k425, "aqy4rnsmsd8jTw"},
	{"data.vis", "13d727e604973f94fd29cceb15d4eda0", 75826529, "deponia3", EngineVersion::k425, "kML8jCwHeNtdY3"},
	{"data.vis", "23df6f7aa24ae10f32048b9bbb48b6d0", 78066964, "deponia4", EngineVersion::k501d2017, "RHgPi6dmqvu6uT"},
	{"dwimb.vis", "04eec11f0accefb88f50ce98273a1a15", 461941926, "dudebeer", EngineVersion::k53, "AGAME4VISPL4"},
	{"data.vis", "4e6a6a0d10fa2fd54473d94a9629211b", 45980291, "harveysneweyes", EngineVersion::k425, "C88EuCDBXvEwKh"},
	{"data.vis", "72edea3432601ae2c4c324e9fc177679", 69007934, "nightoftherabbit", EngineVersion::k503, "vBdK3x8pXRGNhg"},
	{"NineNoirLives.vis", "4103e72ab6776ea7d6bd59c2fbc2b5a9", 380922350, "ninenoirlives", EngineVersion::k53, "AGAME4VISPL4"},
	{"naw.vis", "c664bbda3e5f2bc2544f383df8d1ee1d", 247218325, "notanotherweekend", EngineVersion::k53, "AGAME4VISPL4"},
	// (the two books start with the same 5000 bytes: the size tells them apart. Their executable is of July 2017, but they
	// have been played with the behaviour of 2019)
	{"data.vis", "6dedd5b94225a7354b264de7b6e34777", 158722215, "pillars1", EngineVersion::k501d2019, "gEuXFatgDHPmQ4"},
	{"data.vis", "6dedd5b94225a7354b264de7b6e34777", 158722256, "pillars2", EngineVersion::k501d2019, "gEuXFatgDHPmQ4"},
	{"data.vis", "8527a40ec14a6eaeee008e537dd27ce5", 126638352, "whisperedworld", EngineVersion::k2009, "VSADV3PL"},
	{"data.vis", "beb62c629c5b074785f3b3271ff52337", 115227396, "whisperedworldse", EngineVersion::k425, "KabPoomkPy96kY"}
};

} // End of namespace Visionnaire
