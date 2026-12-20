#include "shannara/verbs.h"

#include "shannara/game.h"
#include "shannara/tables/engine_names.h"

namespace Shannara {

// The verbs' default handlers (the code at 0x2A214 .. of the original, one function per verb; the verb number is in the name). `po` = print_obj, `msg` = a
// SHANSTR message, `exe` = a string of the engine; wprintf's arguments are listed in the order the original substitutes them. Generated from the decoded
// instructions with tools/verb_gen.py, then verified against the oracle matrix.

int verb_62_Attach(Game &g) {
  std::string r1 = g.po(2, g.iobj());
  std::string r2 = g.po(2, g.dobj());
  std::string r3 = g.po(0x51, g.subject(), g.exe(Str::aAttempt).c_str());
  g.print(g.msg(3, 0x0), r3, r2, r1);
  return 1;
}

int verb_65_Catch(Game &g) {
  std::string r1 = g.po(0x44, g.subject(), g.exe(0xA4334).c_str());
  std::string r2 = g.po(2, g.iobj());
  std::string r3 = g.po(2, g.dobj());
  std::string r4 = g.po(0x51, g.subject(), g.exe(0xA4330).c_str());
  g.print(g.msg(3, 0x10), r4, r3, r2, r1);
  return 1;
}

int verb_66_Climb_in(Game &g) {
  std::string r1 = g.po(0x22, g.dobj());
  std::string r2 = g.po(7, g.subject());
  std::string r3 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x14), r3, r2, r1);
  return 1;
}

int verb_67_Climb_on(Game &g) {
  std::string r1 = g.po(0x40, g.subject(), g.exe(0xA4338).c_str());
  std::string r2 = g.po(0x40, g.subject(), g.exe(Str::aTake_1).c_str());
  std::string r3 = g.po(2, g.dobj());
  std::string r4 = g.po(0x51, g.subject(), g.exe(0xA4338).c_str());
  g.print(g.msg(3, 0x15), r4, r3, r2, r1);
  return 1;
}

int verb_35_Cook(Game &g) {
  std::string r1 = g.po(1, g.subject());
  std::string r2 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x16), r2, r1);
  return 1;
}

int verb_36_Cross(Game &g) {
  std::string r1 = g.po(0x40, g.subject(), g.exe(Str::aCome).c_str());
  std::string r2 = g.po(0x40, g.subject(), g.exe(Str::aLook_1).c_str());
  std::string r3 = g.po(2, g.dobj());
  std::string r4 = g.po(0x51, g.subject(), g.exe(Str::aCross_0).c_str());
  g.print(g.msg(3, 0x17), r4, r3, r2, r1);
  return 1;
}

int verb_63_Draw(Game &g) {
  std::string r1 = g.po(0x44, g.subject(), g.exe(Str::aSheathe).c_str());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aStart_1).c_str());
  g.print(g.msg(3, 0x1B), r2, r1);
  return 1;
}

int verb_23_Drink(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x1C), r2, r1);
  return 1;
}

int verb_19_Eat(Game &g) {
  std::string r1 = g.po(0x44, g.dobj(), g.exe(Str::aHave_2).c_str());
  std::string r2 = g.po(0x54, g.subject(), g.exe(0xA4334).c_str());
  std::string r3 = g.po(5, g.subject());
  std::string r4 = g.po(2, g.dobj());
  std::string r5 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x1E), r5, r4, r3, r2, r1);
  return 1;
}

int verb_09_Enter(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x1F), r2, r1);
  return 1;
}

int verb_18_Exit(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aAre).c_str());
  g.print(g.exe(Str::aSnTInS).c_str(), r2, r1);
  return 1;
}

int verb_38_Fill(Game &g) {
  std::string r1 = g.po(0x22, g.dobj());
  std::string r2 = g.po(0x52, g.iobj(), g.exe(0xA4334).c_str());
  g.print(g.msg(3, 0x20), r2, r1);
  return 1;
}

int verb_74_Fill(Game &g) {
  std::string r1 = g.po(0x22, g.iobj());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aDecide_2).c_str());
  g.print(g.msg(3, 0x21), r2, r1);
  return 1;
}

int verb_39_Fish_in(Game &g) {
  std::string r1 = g.po(0x41, g.subject(), g.exe(Str::aAre).c_str());
  g.print(g.msg(3, 0x22), r1);
  return 1;
}

int verb_40_Fix(Game &g) {
  std::string r1 = g.po(0x52, g.dobj(), g.exe(0xA4334).c_str());
  g.print(g.msg(3, 0x23), r1);
  return 1;
}

int verb_69_Follow(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x24), r1);
  return 1;
}

int verb_79_Gag(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x25), r1);
  return 1;
}

int verb_11_Go_to(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x26), r2, r1);
  return 1;
}

int verb_41_Hug(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aGive_1).c_str());
  g.print(g.msg(3, 0x27), r2, r1);
  return 1;
}

int verb_43_Jump_over(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aJump).c_str());
  g.print(g.msg(3, 0x2B), r2, r1);
  return 1;
}

int verb_44_Kiss(Game &g) {
  std::string r1 = g.po(4, g.dobj());
  std::string r2 = g.po(0x11, g.dobj());
  std::string r3 = g.po(0x51, g.subject(), g.exe(Str::aLean).c_str());
  g.print(g.msg(3, 0x2C), r3, r2, r1);
  return 1;
}

int verb_28_Knock_on(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aKnock).c_str());
  g.print(g.msg(3, 0x2D), r2, r1);
  return 1;
}

int verb_75_Lasso(Game &g) {
  std::string r1 = g.po(0x40, g.subject(), g.exe(Str::aMiss).c_str());
  std::string r2 = g.po(2, g.dobj());
  std::string r3 = g.po(0x40, g.subject(), g.exe(Str::aToss).c_str());
  std::string r4 = g.po(0x51, g.subject(), g.exe(0xA43AC).c_str());
  g.print(g.msg(3, 0x30), r4, r3, r2, r1);
  return 1;
}

int verb_71_Lean_on(Game &g) {
  std::string r1 = g.po(0x40, g.subject(), g.exe(Str::aStand).c_str());
  std::string r2 = g.po(2, g.dobj());
  std::string r3 = g.po(0x51, g.subject(), g.exe(Str::aLean).c_str());
  g.print(g.msg(3, 0x31), r3, r2, r1);
  return 1;
}

int verb_78_Lie_on(Game &g) {
  g.print(g.msg(3, 0x32));
  return 1;
}

int verb_53_Lift(Game &g) {
  std::string r1 = g.po(6, g.dobj());
  std::string r2 = g.po(0x44, g.subject(), g.exe(Str::aPut_1).c_str());
  std::string r3 = g.po(0x44, g.subject(), g.exe(Str::aAre).c_str());
  std::string r4 = g.po(0x40, g.subject(), g.exe(Str::aDiscover).c_str());
  std::string r5 = g.po(2, g.dobj());
  std::string r6 = g.po(0x51, g.subject(), g.exe(Str::aStart_1).c_str());
  g.print(g.msg(3, 0x33), r6, r5, r4, r3, r2, r1);
  return 1;
}

int verb_46_Listen_to(Game &g) {
  std::string r1 = g.po(0x40, g.subject(), g.exe(Str::aHear_0).c_str());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aStop).c_str());
  g.print(g.msg(3, 0x36), r2, r1);
  return 1;
}

int verb_47_Mix(Game &g) {
  std::string r1 = g.po(0x41, g.subject(), g.exe(0xA4334).c_str());
  g.print(g.msg(3, 0x37), r1);
  return 1;
}

int verb_25_Move(Game &g) {
  std::string r1 = g.po(0x52, g.dobj(), g.exe(0xA4334).c_str());
  g.print(g.exe(Str::aSnTBudge).c_str(), r1);
  return 1;
}

int verb_64_Oil(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aPour_0).c_str());
  g.print(g.msg(3, 0x3A), r2, r1);
  return 1;
}

int verb_49_Pour(Game &g) {
  std::string r1 = g.po(0x44, g.subject(), g.exe(Str::aHave_2).c_str());
  std::string r2 = g.po(1, g.subject());
  g.print(g.msg(3, 0x3B), r2, r1);
  return 1;
}

int verb_50_Pry(Game &g) {
  std::string r1 = g.po(0x40, g.subject(), g.exe(Str::aMeet).c_str());
  std::string r2 = g.po(2, g.dobj());
  std::string r3 = g.po(0x51, g.subject(), g.exe(Str::aAttempt).c_str());
  g.print(g.msg(3, 0x3C), r3, r2, r1);
  return 1;
}

int verb_29_Pull(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x3D), r1);
  return 1;
}

int verb_77_Pump(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x3E), r1);
  return 1;
}

int verb_26_Push(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aPush_0).c_str());
  g.print(g.msg(3, 0x3F), r2, r1);
  return 1;
}

int verb_13_Read(Game &g) {
  std::string r1 = g.po(0x40, g.subject(), g.exe(Str::aLearn).c_str());
  std::string r2 = g.po(2, g.dobj());
  std::string r3 = g.po(0x51, g.subject(), g.exe(Str::aScan).c_str());
  g.print(g.msg(3, 0x40), r3, r2, r1);
  return 1;
}

int verb_52_Ring(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aRing_0).c_str());
  g.print(g.msg(3, 0x42), r2, r1);
  return 1;
}

int verb_54_Search(Game &g) {
  g.print(g.msg(3, 0x43));
  return 1;
}

int verb_55_Sit_on(Game &g) {
  std::string r1 = g.po(0x40, g.subject(), g.exe(Str::aStand).c_str());
  std::string r2 = g.po(2, g.dobj());
  std::string r3 = g.po(0x51, g.subject(), g.exe(0xA4468).c_str());
  g.print(g.msg(3, 0x4A), r3, r2, r1);
  return 1;
}

int verb_56_Smell(Game &g) {
  std::string r1 = g.po(6, g.dobj());
  std::string r2 = g.po(1, g.subject());
  std::string r3 = g.po(0x12, g.dobj());
  g.print(g.msg(3, 0x4B), r3, r2, r1);
  return 1;
}

int verb_73_Swing_from(Game &g) {
  std::string r1 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x4C), r1);
  return 1;
}

int verb_57_Tear(Game &g) {
  std::string r1 = g.po(0x41, g.subject(), g.exe(Str::aAre).c_str());
  g.print(g.msg(3, 0x4D), r1);
  return 1;
}

int verb_30_Throw(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x44, g.subject(), g.exe(Str::aKeep).c_str());
  std::string r3 = g.po(4, g.subject());
  std::string r4 = g.po(2, g.iobj());
  std::string r5 = g.po(2, g.dobj());
  std::string r6 = g.po(0x51, g.subject(), g.exe(Str::aThink_0).c_str());
  g.print(g.msg(3, 0x4E), r6, r5, r4, r3, r2, r1);
  return 1;
}

int verb_58_Touch(Game &g) {
  std::string r1 = g.po(4, g.subject());
  std::string r2 = g.po(0x44, g.dobj(), g.exe(Str::aFeel).c_str());
  std::string r3 = g.po(2, g.dobj());
  std::string r4 = g.po(0x51, g.subject(), g.exe(Str::aTouch_0).c_str());
  g.print(g.msg(3, 0x4F), r4, r3, r2, r1);
  return 1;
}

int verb_59_Turn(Game &g) {
  std::string r1 = g.po(6, g.dobj());
  std::string r2 = g.po(0x40, g.subject(), g.exe(Str::aTurn_0).c_str());
  std::string r3 = g.po(2, g.dobj());
  std::string r4 = g.po(0x51, g.subject(), g.exe(Str::aTurn_0).c_str());
  g.print(g.msg(3, 0x52), r4, r3, r2, r1);
  return 1;
}

int verb_20_Use(Game &g) {
  std::string r1 = g.po(2, g.dobj());
  std::string r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x55), r2, r1);
  return 1;
}

int verb_76_Wade_in(Game &g) {
  std::string r1 = g.po(0x22, g.dobj());
  std::string r2 = g.po(0x51, g.subject(), g.exe(Str::aHave_2).c_str());
  g.print(g.msg(3, 0x56), r2, r1);
  return 1;
}

void registerVerbs(Game &g) {
	g.setVerbDefault(62, verb_62_Attach);
	g.setVerbDefault(65, verb_65_Catch);
	g.setVerbDefault(66, verb_66_Climb_in);
	g.setVerbDefault(67, verb_67_Climb_on);
	g.setVerbDefault(35, verb_35_Cook);
	g.setVerbDefault(36, verb_36_Cross);
	g.setVerbDefault(63, verb_63_Draw);
	g.setVerbDefault(23, verb_23_Drink);
	g.setVerbDefault(19, verb_19_Eat);
	g.setVerbDefault(9, verb_09_Enter);
	g.setVerbDefault(18, verb_18_Exit);
	g.setVerbDefault(38, verb_38_Fill);
	g.setVerbDefault(74, verb_74_Fill);
	g.setVerbDefault(39, verb_39_Fish_in);
	g.setVerbDefault(40, verb_40_Fix);
	g.setVerbDefault(69, verb_69_Follow);
	g.setVerbDefault(79, verb_79_Gag);
	g.setVerbDefault(11, verb_11_Go_to);
	g.setVerbDefault(41, verb_41_Hug);
	g.setVerbDefault(43, verb_43_Jump_over);
	g.setVerbDefault(44, verb_44_Kiss);
	g.setVerbDefault(28, verb_28_Knock_on);
	g.setVerbDefault(75, verb_75_Lasso);
	g.setVerbDefault(71, verb_71_Lean_on);
	g.setVerbDefault(78, verb_78_Lie_on);
	g.setVerbDefault(53, verb_53_Lift);
	g.setVerbDefault(46, verb_46_Listen_to);
	g.setVerbDefault(47, verb_47_Mix);
	g.setVerbDefault(25, verb_25_Move);
	g.setVerbDefault(64, verb_64_Oil);
	g.setVerbDefault(49, verb_49_Pour);
	g.setVerbDefault(50, verb_50_Pry);
	g.setVerbDefault(29, verb_29_Pull);
	g.setVerbDefault(77, verb_77_Pump);
	g.setVerbDefault(26, verb_26_Push);
	g.setVerbDefault(13, verb_13_Read);
	g.setVerbDefault(52, verb_52_Ring);
	g.setVerbDefault(54, verb_54_Search);
	g.setVerbDefault(55, verb_55_Sit_on);
	g.setVerbDefault(56, verb_56_Smell);
	g.setVerbDefault(73, verb_73_Swing_from);
	g.setVerbDefault(57, verb_57_Tear);
	g.setVerbDefault(30, verb_30_Throw);
	g.setVerbDefault(58, verb_58_Touch);
	g.setVerbDefault(59, verb_59_Turn);
	g.setVerbDefault(20, verb_20_Use);
	g.setVerbDefault(76, verb_76_Wade_in);
}

} // namespace Shannara
