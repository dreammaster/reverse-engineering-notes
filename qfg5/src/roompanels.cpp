/*
 * The engine's own pages that rooms open. The port describes each as a RoomPanel (title, lines, a number to type, buttons) and lets the host
 * draw it; what the buttons do is the original's.
 *
 * The bank (QGGame +0x25C, sub_401BF0): money goes from the purse (item 0x18B47) to the account at game+0x560 and back, and here the hero pays
 * the entry fee of the Rites of Rulership. Its words are lines (22, 8, n) of the labels' tree.
 */
#include "roomengine.h"
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>

namespace {
enum { kEntered = 390, kEntryFee = 1000, kMostMoney = 9999999 };
enum { kDeposit = 1, kWithdraw, kLess, kMore, kConfirm, kLeave, kFee };
} // End of anonymous namespace

void RoomEngine::openBank(uint32_t done, int roomTree, int labels) {
	_panelKind = kBankPanel;
	_panelDone = done;
	_panelTree = roomTree;
	_panelLabels = labels;
	_panelNumber = 0;
	_motto = 1 + (int)random(6);
	_bankDeposit = _inventory.money() > bankMoney();
	_bankDeposited = false;
	newMessageTree(160);   // the words on the buttons
	showBank();
}

void RoomEngine::showBank() {
	const auto label = [this](int cond, int seq = 1) {
		return _world->lineText(_panelLabels, 22, 8, cond, seq);
	};
	char number[32];
	_panel = RoomPanel();
	_panel.title = label(7);
	_panel.motto = label(9, _motto);
	snprintf(number, sizeof number, ": %d", _inventory.money());
	_panel.lines.push_back(label(19) + number);
	snprintf(number, sizeof number, ": %d", bankMoney());
	_panel.lines.push_back(label(5) + number);
	const bool entered = flag(kEntered);
	_panel.lines.push_back(entered ? label(8) : label(2) + " - " + label(3));
	_panel.entryLabel = label(_bankDeposit ? 24 : 25);
	snprintf(number, sizeof number, "%d", _panelNumber);
	_panel.entry = number;
	const RoomPanel::Button buttons[] = {
		{kDeposit, label(22), 170, 270, RoomPanel::kSmall}, {kWithdraw, label(23), 382, 270, RoomPanel::kSmall},
		{kLess, "", 228, 238, RoomPanel::kMinusSign}, {kMore, "", 388, 238, RoomPanel::kPlusSign},
		{kConfirm, _world->lineText(160, 1, 0, 0), 170, 340, RoomPanel::kSmall},
		{kLeave, _world->lineText(160, 2, 0, 0), 382, 340, RoomPanel::kSmall}
	};
	_panel.buttons.assign(buttons, buttons + 6);
	if (!entered) {
		const RoomPanel::Button fee = {kFee, label(2), 244, 306, RoomPanel::kWide};
		_panel.buttons.push_back(fee);
	}
}

void RoomEngine::bankButton(int id) {
	const int purse = _inventory.money(), account = bankMoney(), most = _bankDeposit ? purse : account;
	const int step = (most + 5) / 10;
	switch (id) {
	case kDeposit:
	case kWithdraw:
		_bankDeposit = id == kDeposit;
		_panelNumber = 0;
		break;
	case kLess:
		_panelNumber = std::max(0, _panelNumber - step);
		break;
	case kMore:
		_panelNumber = std::min(most, _panelNumber + step);
		break;
	case kConfirm: {
		const int amount = std::min(_panelNumber, most);
		if (amount <= 0)
			break;
		_inventory.pay(_bankDeposit ? amount : -amount);
		setBankMoney(account + (_bankDeposit ? amount : -amount));
		_bankDeposited |= _bankDeposit;
		sayLine(_panelTree, 1, 8, _bankDeposit ? 46 : 47, later(0));
		_panelNumber = 0;
		break;
	}
	case kFee:   // out of the purse, or else out of the account first
		if (purse + account < kEntryFee) {
			sayLine(_panelLabels, 22, 8, 1, later(0));
			break;
		}
		if (purse >= kEntryFee) {
			_inventory.pay(kEntryFee);
		} else if (account > kEntryFee) {
			setBankMoney(account - kEntryFee);
		} else {
			setBankMoney(0);
			_inventory.pay(kEntryFee - account);
		}
		setFlag(kEntered, true);
		sayLine(_panelTree, 1, 8, 32, later(0));
		break;
	case kLeave:
		// someone saving up towards the fee is encouraged
		if (_bankDeposited && _bankDeposit && purse + account < kEntryFee && !flag(kEntered))
			sayLine(_panelTree, 1, 8, 48, later(0));
		closePanel();
		return;
	default:
		return;
	}
	showBank();
}

void RoomEngine::closePanel() {
	_panelKind = kNoPanel;
	const uint32_t done = _panelDone;
	_panelDone = 0;
	if (done && isCode(done))
		call(done, 0, 2, 0, 0);
}

void RoomEngine::panelButton(int id) {
	if (_panelKind == kBankPanel)
		bankButton(id);
}

void RoomEngine::panelKey(int key) {
	if (_panelKind != kBankPanel)
		return;
	if (key == 27) {
		bankButton(kLeave);
	} else if (key == 13) {
		bankButton(kConfirm);
	} else if (key == 8) {
		_panelNumber /= 10;
		showBank();
	} else if (key >= '0' && key <= '9') {
		const int most = _bankDeposit ? _inventory.money() : bankMoney();
		_panelNumber = std::min(std::min(_panelNumber * 10 + (key - '0'), most), (int)kMostMoney);
		showBank();
	}
}
