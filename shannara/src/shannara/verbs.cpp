#include "shannara/verbs.h"

#include "shannara/game.h"
#include "shannara/tables/engine_names.h"

namespace Shannara {

uint32_t object_get_display_name_(Game &g, uint32_t eax, uint32_t);
uint32_t advance_time_(Game &g, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp);

// The verbs' default handlers (the code at 0x2A214 .. of the original, one function per verb; the verb number is in the name). `po` = print_obj, `msg` = a
// SHANSTR message, `exe` = a string of the engine; wprintf's arguments are listed in the order the original substitutes them. Generated from the decoded
// instructions with tools/verb_gen.py, then verified against the oracle matrix.

int verb_16(Game &g) {
  std::string r2;
  int v1;
  if (g.rd8(0xCD930) == 0) goto L_2A22B;
  v1 = g.goDirection(g.rd8(0xCD930));
  goto L_2A24C;
L_2A22B:
  r2 = g.po(0x11, g.subject());
  g.print(g.msg(2, 0x0), r2);
L_2A24C:
  return 1;
}

int verb_05_Close(Game &g) {
  std::string r3, r4, r5, r6, r10;
  int v1, v2, v8;
  v1 = g.world().hasAttr(g.dobj(), 0xD);
  if (v1 == 0) goto L_2A49F;
  v2 = g.world().hasAttr(g.dobj(), 0xC);
  if (v2 != 0) goto L_2A3F8;
  r3 = g.po(0x52, g.dobj(), g.exe(Str::aAre_0).c_str());
  g.print(g.exe(Str::aSnTOpen_0).c_str(), r3);
  goto L_2A4C0;
L_2A3F8:
  if (g.subject() == 0) goto L_2A40F;
  if (g.subject() != 3) goto L_2A432;
L_2A40F:
  r4 = g.po(2, g.dobj());
  g.print(g.exe(Str::aYouCloseS).c_str(), r4);
  goto L_2A467;
L_2A432:
  r5 = g.po(2, g.dobj());
  r6 = g.po(0x11, g.subject());
  g.print(g.exe(Str::aSClosesS).c_str(), r6, r5);
L_2A467:
  g.world().clearAttr(g.dobj(), 0xC);
  v8 = g.world().defaultVerb(g.dobj());
  if (v8 != 5) goto L_2A4C0;
  g.world().setDefaultVerb(g.dobj(), 4);
  goto L_2A4C0;
L_2A49F:
  r10 = g.po(0x12, g.dobj());
  g.print(g.msg(2, 0x2), r10);
L_2A4C0:
  return 1;
}

int verb_10_Give(Game &g) {
  std::string r2, r3, r4, r5, r6, r8, r9, r10, r15, r16;
  int v1, v7, v11, v12, v13, v14;
  v1 = g.world().hasAttr(g.dobj(), 0x10);
  if (v1 == 0) goto L_2A639;
  if (g.subject() != 3) goto L_2A607;
  r2 = g.po(0x22, g.dobj());
  g.print(g.msg(2, 0x4), r2);
  goto L_2A77F;
L_2A607:
  r3 = g.po(0x22, g.dobj());
  r4 = g.po(0x11, g.subject());
  g.print(g.msg(2, 0x5), r4, r3);
  goto L_2A77F;
L_2A639:
  if (g.iobj() != 0xA) goto L_2A683;
  r5 = g.po(4, g.dobj());
  r6 = g.po(2, g.dobj());
  g.print(g.msg(2, 0x6), r6, r5);
  return 1;
L_2A683:
  v7 = g.partyHasMember(g.iobj());
  if (v7 == 0) goto L_2A6FA;
  r8 = g.po(1, g.iobj());
  r9 = g.po(2, g.dobj());
  r10 = g.po(0x51, g.subject(), g.exe(Str::aGive_0).c_str());
  g.print(g.exe(Str::aSSToS).c_str(), r10, r9, r8);
  g.moveObject(g.dobj(), g.iobj(), 0);
  return 1;
L_2A6FA:
  v12 = g.world().hasAttr(g.iobj(), 0x17);
  if (v12 == 0) goto L_2A74A;
  v13 = g.world().hasAttr(g.iobj(), 8);
  if (v13 == 0) goto L_2A74A;
  v14 = g.command(0x18, g.dobj(), g.iobj());
  return 1;
L_2A74A:
  r15 = g.po(0x23, g.iobj());
  r16 = g.po(0x11, g.subject());
  g.print(g.msg(2, 0x7), r16, r15);
L_2A77F:
  return 1;
}

int verb_24_Show(Game &g) {
  std::string r4, r5, r6, r7;
  int v1, v2, v3;
  v1 = g.world().hasAttr(g.iobj(), 0x17);
  if (v1 == 0) goto L_2A802;
  v2 = g.world().hasAttr(g.iobj(), 8);
  if (v2 == 0) goto L_2A802;
  v3 = g.world().hasAttr(g.iobj(), 0x18);
  if (v3 != 0) goto L_2A802;
  r4 = g.po(2, g.dobj());
  r5 = g.po(0x11, g.iobj());
  g.print(g.msg(2, 0x8), r5, r4);
  goto L_2A848;
L_2A802:
  if (g.iobj() != 3) goto L_2A82A;
  r6 = g.po(2, g.dobj());
  g.print(g.msg(2, 0x9), r6);
  goto L_2A848;
L_2A82A:
  r7 = g.po(0x42, g.iobj(), g.exe(Str::aShow_1).c_str());
  g.print(g.msg(2, 0xA), r7);
L_2A848:
  return 1;
}

int verb_07_Look(Game &g) {
  int v1;
  v1 = g.callObjectHandler(g.currentRoom(), 8);
  return 1;
}

int verb_03_Look_at(Game &g) {
  std::string r3, r8, r9, r10, r11, r18, r22, r23, r27, r28, r29, r30, r31, r32, r33, r34;
  int v1, v2, v4, v5, v6, v7, v12, v13, v14, v15, v16, v17, v19, v20, v21, v24, v25, v26;
  if (g.dobj() == g.currentRoom()) goto L_2A881;
  if (g.dobj() != 0) goto L_2A88B;
L_2A881:
  v1 = verb_07_Look(g);
  goto L_2ABFF;
L_2A88B:
  if (g.world().type(g.dobj()) != 5) goto L_2A8ED;
  v2 = g.childCount(g.dobj(), 0);
  if (v2 == 0) goto L_2A8ED;
  r3 = g.po(0x52, g.dobj(), g.exe(Str::aAre_0).c_str());
  g.print(g.exe(Str::aSHolding).c_str(), r3);
  v4 = g.listContents(g.dobj(), 0);
  g.print(std::string(1, (char)0x2E));
  return 1;
L_2A8ED:
  v6 = g.world().hasAttr(g.dobj(), 0x14);
  if (v6 == 0) goto L_2A9B1;
  v7 = g.childCount(g.dobj(), 1);
  if (v7 != 0) goto L_2A954;
  r8 = g.po(2, g.dobj());
  r9 = g.po(0x51, g.subject(), g.exe(0xA4200).c_str());
  g.print(g.msg(2, 0xB), r9, r8);
  goto L_2ABFF;
L_2A954:
  r10 = g.po(0x41, g.subject(), g.exe(0xA4204).c_str());
  r11 = g.po(2, g.dobj());
  g.print(g.exe(Str::aOnSS).c_str(), r11, r10);
  v12 = g.listContents(g.dobj(), 1);
  g.print(std::string(1, (char)0x2E));
  return 1;
L_2A9B1:
  v14 = g.world().hasAttr(g.dobj(), 0xB);
  if (v14 == 0) goto L_2AB4A;
  v15 = g.world().hasAttr(g.dobj(), 0xC);
  if (v15 != 0) goto L_2A9FB;
  v16 = g.world().hasAttr(g.dobj(), 0xF);
  if (v16 == 0) goto L_2ABFF;
L_2A9FB:
  v17 = g.world().hasAttr(g.dobj(), 0xC);
  if (v17 != 0) goto L_2AA37;
  r18 = g.po(0x52, g.dobj(), g.exe(Str::aAre_0).c_str());
  g.print(g.exe(Str::aSClosed).c_str(), r18);
L_2AA37:
  v19 = g.childCount(g.dobj(), 1);
  if (v19 == 0) goto L_2AAD9;
  v20 = (g.world().location(3) == g.dobj());
  if (v20 == 0) goto L_2AA77;
  g.print(g.msg(2, 0xC));
  goto L_2AA81;
L_2AA77:
  g.print(std::string(1, (char)0x57));
L_2AA81:
  r22 = g.po(1, g.subject());
  r23 = g.po(2, g.dobj());
  g.print(g.msg(2, 0xD), r23, r22);
  v24 = g.listContents(g.dobj(), 1);
  g.print(std::string(1, (char)0x2E));
  return 1;
L_2AAD9:
  v26 = (g.world().location(3) == g.dobj());
  if (v26 == 0) goto L_2AB1D;
  r27 = g.po(0x42, g.dobj(), g.exe(Str::aAre_0).c_str());
  g.print(g.msg(2, 0xE), r27);
  return 1;
L_2AB1D:
  r28 = g.po(0x52, g.dobj(), g.exe(Str::aAre_0).c_str());
  g.print(g.exe(Str::aSEmpty).c_str(), r28);
  return 1;
L_2AB4A:
  if (g.subject() == 3) goto L_2ABC5;
  r29 = g.po(6, g.dobj());
  r30 = g.po(0x40, g.subject(), g.exe(Str::aMake).c_str());
  r31 = g.po(2, g.dobj());
  r32 = g.po(0x51, g.subject(), g.exe(Str::aLook_0).c_str());
  g.print(g.msg(2, 0xF), r32, r31, r30, r29);
  return 1;
L_2ABC5:
  r33 = g.po(2, g.dobj());
  r34 = g.po(0x51, g.subject(), g.exe(0xA4204).c_str());
  g.print(g.msg(2, 0x10), r34, r33);
L_2ABFF:
  return 1;
}

int verb_04_Open(Game &g) {
  int ebx = 0;
  std::string r2, r3, r6, r10, r11, r12, r16, r22;
  int v1, v4, v5, v7, v13, v14, v15, v17, v18, v19, v20;
  ebx = 0;
  if (g.world().type(g.dobj()) != 1) goto L_2AD2D;
  if (g.dobj() != g.currentRoom()) goto L_2AD0A;
  v1 = g.world().hasAttr(g.dobj(), 0x12);
  if (v1 != 0) goto L_2AD0A;
  r2 = g.po(2, g.dobj());
  g.print(g.msg(2, 0x12), r2);
  goto L_2AF2E;
L_2AD0A:
  r3 = g.po(0x52, g.dobj(), g.exe(Str::aAre_0).c_str());
  g.print(g.exe(Str::aSnTClosed).c_str(), r3);
  goto L_2AF2E;
L_2AD2D:
  if (g.world().type(g.dobj()) != 5) goto L_2AD44;
  g.print(g.msg(2, 0x13));
  goto L_2AF2E;
L_2AD44:
  v4 = g.goDoor(g.dobj());
  if (v4 != 0) goto L_2AF2E;
  v5 = g.world().hasAttr(g.dobj(), 0xC);
  if (v5 == 0) goto L_2AD9D;
  r6 = g.po(0x52, g.dobj(), g.exe(Str::aAre_0).c_str());
  g.print(g.msg(2, 0x14), r6);
  return 1;
L_2AD9D:
  v7 = g.world().hasAttr(g.dobj(), 0xD);
  if (v7 == 0) goto L_2AF0D;
  g.world().setAttr(g.dobj(), 0xC);
  g.world().setAttr(g.dobj(), 5);
  if (g.subject() == 0) goto L_2ADF2;
  if (g.subject() != 3) goto L_2AE15;
L_2ADF2:
  r10 = g.po(2, g.dobj());
  g.print(g.exe(Str::aYouOpenS).c_str(), r10);
  goto L_2AE4A;
L_2AE15:
  r11 = g.po(2, g.dobj());
  r12 = g.po(0x11, g.subject());
  g.print(g.exe(Str::aSOpensS).c_str(), r12, r11);
L_2AE4A:
  v13 = g.world().hasAttr(g.dobj(), 0xB);
  if (v13 == 0) goto L_2AEC9;
  v14 = g.world().hasAttr(g.dobj(), 0xF);
  if (v14 != 0) goto L_2AEC9;
  v15 = g.childCount(g.dobj(), 1);
  if (v15 == 0) goto L_2AEC9;
  r16 = g.po(0x41, g.subject(), g.exe(Str::aFind).c_str());
  g.print(g.exe(Str::aInsideS).c_str(), r16);
  ebx = 1;
  v17 = g.listContents(g.dobj(), 1);
L_2AEC9:
  g.print(std::string(1, (char)0x2E));
  if (ebx == 0) goto L_2AEE1;
  g.updateRoomLight(1);
L_2AEE1:
  v20 = g.world().defaultVerb(g.dobj());
  if (v20 != 4) goto L_2AF2E;
  g.world().setDefaultVerb(g.dobj(), 5);
  return 1;
L_2AF0D:
  r22 = g.po(0x12, g.dobj());
  g.print(g.msg(2, 0x15), r22);
L_2AF2E:
  return 1;
}

int verb_06_Talk_to(Game &g) {
  std::string r1, r2, r3;
  if (g.world().type(g.dobj()) != 5) goto L_2B881;
  r1 = g.po(6, g.subject());
  r2 = g.po(0x52, g.dobj(), g.exe(Str::aIgnore).c_str());
  g.print(g.exe(Str::aSS_3).c_str(), r2, r1);
  goto L_2B8A2;
L_2B881:
  r3 = g.po(0x12, g.dobj());
  g.print(g.exe(Str::aSCanTTalk).c_str(), r3);
L_2B8A2:
  return 1;
}

int verb_62_Attach(Game &g) {
  std::string r1, r2, r3;
  r1 = g.po(2, g.iobj());
  r2 = g.po(2, g.dobj());
  r3 = g.po(0x51, g.subject(), g.exe(Str::aAttempt).c_str());
  g.print(g.msg(3, 0x0), r3, r2, r1);
  return 1;
}

int verb_31_Attack(Game &g) {
  std::string r1, r2, r3, r4, r5, r6, r7, r8, r12, r13, r14;
  int v9, v10, v11;
  if ((unsigned)(g.dobj()) < (unsigned)(0xCE)) goto L_2BA28;
  if ((unsigned)(g.dobj()) <= (unsigned)(0xD0)) goto L_2BA32;
  if ((unsigned)(g.dobj()) < (unsigned)(0xD3)) goto L_2BAC8;
  if ((unsigned)(g.dobj()) <= (unsigned)(0xD3)) goto L_2BA32;
  if ((unsigned)(g.dobj()) < (unsigned)(0x212)) goto L_2BAC8;
  if ((unsigned)(g.dobj()) <= (unsigned)(0x215)) goto L_2BA73;
  goto L_2BAC8;
L_2BA28:
  if (g.dobj() != 0xC7) goto L_2BAC8;
L_2BA32:
  r1 = g.po(5, g.subject());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aAre).c_str());
  g.print(g.msg(3, 0x1), r2, r1);
  return 1;
L_2BA73:
  r3 = g.po(2, g.iobj());
  r4 = g.po(2, g.dobj());
  r5 = g.po(0x51, g.subject(), g.exe(Str::aWaste).c_str());
  g.print(g.msg(3, 0x2), r5, r4, r3);
  return 1;
L_2BAC8:
  if (g.subject() == 3) goto L_2BB2D;
  r6 = g.po(0x22, g.dobj());
  r7 = g.po(0x44, g.subject(), g.exe(Str::aSee).c_str());
  r8 = g.po(0x51, g.subject(), g.exe(Str::aSay).c_str());
  g.print(g.msg(3, 0x3), r8, r7, r6);
  goto L_2BBD1;
L_2BB2D:
  v9 = g.world().hasAttr(g.dobj(), 0x17);
  if (v9 == 0) goto L_2BB97;
  v10 = g.world().hasAttr(g.dobj(), 0x18);
  if (v10 != 0) goto L_2BB97;
  v11 = g.world().hasAttr(g.dobj(), 8);
  if (v11 == 0) goto L_2BB97;
  r12 = g.po(0x12, g.dobj());
  g.print(g.msg(3, 0x4), r12);
  return 1;
L_2BB97:
  r13 = g.po(6, g.dobj());
  r14 = g.po(0x52, g.dobj(), g.exe(Str::aHave_2).c_str());
  g.print(g.msg(3, 0x5), r14, r13);
L_2BBD1:
  return 1;
}

int verb_32_Break(Game &g) {
  std::string r3, r5, r6, r7, r8, r9, r10, r11;
  int v1, v2, v4;
  v1 = g.world().hasAttr(g.dobj(), 0x17);
  if (v1 == 0) goto L_2BC26;
  v2 = g.world().hasAttr(g.dobj(), 8);
  if (v2 == 0) goto L_2BC26;
  r3 = g.po(0x14, g.dobj());
  g.print(g.msg(3, 0x6), r3);
L_2BC26:
  v4 = (g.world().location(g.dobj()) == g.subject());
  if (v4 == 0) goto L_2BCA9;
  r5 = g.po(6, g.dobj());
  r6 = g.po(0x40, g.subject(), g.exe(Str::aDecide_2).c_str());
  r7 = g.po(2, g.dobj());
  r8 = g.po(0x51, g.subject(), g.exe(Str::aToy).c_str());
  g.print(g.msg(3, 0x7), r8, r7, r6, r5);
  goto L_2BD1D;
L_2BCA9:
  if (g.subject() == 0) goto L_2BCC0;
  if (g.subject() != 3) goto L_2BCE8;
L_2BCC0:
  r9 = g.po(0x22, g.dobj());
  g.print(g.msg(3, 0x8), r9);
  return 1;
L_2BCE8:
  r10 = g.po(2, g.dobj());
  r11 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x9), r11, r10);
L_2BD1D:
  return 1;
}

int verb_33_Burn(Game &g) {
  std::string r3, r5, r6, r7, r8;
  int v1, v2, v4;
  v1 = g.world().hasAttr(g.dobj(), 0x17);
  if (v1 == 0) goto L_2BD72;
  v2 = g.world().hasAttr(g.dobj(), 8);
  if (v2 == 0) goto L_2BD72;
  r3 = g.po(0x14, g.dobj());
  g.print(g.msg(3, 0xA), r3);
L_2BD72:
  v4 = g.carrier(g.dobj());
  if (v4 == 0) goto L_2BDB2;
  r5 = g.po(6, g.dobj());
  r6 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0xB), r6, r5);
  goto L_2BDE7;
L_2BDB2:
  r7 = g.po(5, g.subject());
  r8 = g.po(2, g.dobj());
  g.print(g.msg(3, 0xC), r8, r7);
L_2BDE7:
  return 1;
}

int verb_34_Carve(Game &g) {
  std::string r1, r2;
  if (g.subject() != 5) goto L_2BE1D;
  r1 = g.po(0x52, g.dobj(), g.exe(Str::aAre).c_str());
  g.print(g.msg(3, 0xD), r1);
  goto L_2BE54;
L_2BE1D:
  if (g.subject() == 3) goto L_2BE2C;
  if (g.subject() != 0) goto L_2BE3B;
L_2BE2C:
  g.print(g.msg(3, 0xE));
  goto L_2BE54;
L_2BE3B:
  r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0xF), r2);
L_2BE54:
  return 1;
}

int verb_72_Cast(Game &g) {
  int v1;
  v1 = g.command(0x1E, g.dobj(), g.iobj());
  return v1;
}

int verb_65_Catch(Game &g) {
  std::string r1, r2, r3, r4;
  r1 = g.po(0x44, g.subject(), g.exe(0xA4334).c_str());
  r2 = g.po(2, g.iobj());
  r3 = g.po(2, g.dobj());
  r4 = g.po(0x51, g.subject(), g.exe(0xA4330).c_str());
  g.print(g.msg(3, 0x10), r4, r3, r2, r1);
  return 1;
}

int verb_08_Climb(Game &g) {
  std::string r1;
  if ((unsigned)(g.dobj()) < (unsigned)(0xCE)) goto L_2BF31;
  if ((unsigned)(g.dobj()) <= (unsigned)(0xD0)) goto L_2BF08;
  if (g.dobj() != 0xD3) goto L_2BF31;
L_2BF08:
  if (g.currentRoom() != 0xC6) goto L_2BF1E;
  g.print(g.msg(3, 0x11));
  goto L_2BF2B;
L_2BF1E:
  g.print(g.msg(3, 0x12));
L_2BF2B:
  return 1;
L_2BF31:
  r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x13), r1);
  return 1;
}

int verb_66_Climb_in(Game &g) {
  std::string r1, r2, r3;
  r1 = g.po(0x22, g.dobj());
  r2 = g.po(7, g.subject());
  r3 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x14), r3, r2, r1);
  return 1;
}

int verb_67_Climb_on(Game &g) {
  std::string r1, r2, r3, r4;
  r1 = g.po(0x40, g.subject(), g.exe(0xA4338).c_str());
  r2 = g.po(0x40, g.subject(), g.exe(Str::aTake_1).c_str());
  r3 = g.po(2, g.dobj());
  r4 = g.po(0x51, g.subject(), g.exe(0xA4338).c_str());
  g.print(g.msg(3, 0x15), r4, r3, r2, r1);
  return 1;
}

int verb_35_Cook(Game &g) {
  std::string r1, r2;
  r1 = g.po(1, g.subject());
  r2 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x16), r2, r1);
  return 1;
}

int verb_36_Cross(Game &g) {
  std::string r1, r2, r3, r4;
  r1 = g.po(0x40, g.subject(), g.exe(Str::aCome).c_str());
  r2 = g.po(0x40, g.subject(), g.exe(Str::aLook_1).c_str());
  r3 = g.po(2, g.dobj());
  r4 = g.po(0x51, g.subject(), g.exe(Str::aCross_0).c_str());
  g.print(g.msg(3, 0x17), r4, r3, r2, r1);
  return 1;
}

int verb_37_Cut(Game &g) {
  std::string r4, r6, r8, r9;
  int v1, v2, v3, v5, v7;
  v1 = g.carrier(g.dobj());
  if (v1 == 0) goto L_2C13E;
  v2 = (g.world().location(g.dobj()) == 3);
  if (v2 != 0) goto L_2C13E;
  v3 = g.world().location(g.dobj());
  r4 = g.po(5, v3);
  v5 = g.world().location(g.dobj());
  r6 = g.po(0x11, v5);
  g.print(g.msg(3, 0x18), r6, r4);
  return 1;
L_2C13E:
  if ((unsigned)(g.dobj()) < (unsigned)(0xC7)) goto L_2C1EA;
  if ((unsigned)(g.dobj()) <= (unsigned)(0xC7)) goto L_2C230;
  if ((unsigned)(g.dobj()) < (unsigned)(0xF1)) goto L_2C1A2;
  if ((unsigned)(g.dobj()) <= (unsigned)(0xF2)) goto L_2C245;
  if ((unsigned)(g.dobj()) < (unsigned)(0x119)) goto L_2C193;
  if ((unsigned)(g.dobj()) <= (unsigned)(0x119)) goto L_2C245;
  if ((unsigned)(g.dobj()) < (unsigned)(0x159)) goto L_2C1CB;
  if ((unsigned)(g.dobj()) <= (unsigned)(0x15F)) goto L_2C245;
  if (g.dobj() == 0x161) goto L_2C245;
  goto L_2C1CB;
L_2C193:
  if (g.dobj() == 0x117) goto L_2C245;
  goto L_2C1CB;
L_2C1A2:
  if ((unsigned)(g.dobj()) < (unsigned)(0xCE)) goto L_2C1C1;
  if ((unsigned)(g.dobj()) <= (unsigned)(0xD0)) goto L_2C230;
  if (g.dobj() == 0xD3) goto L_2C230;
  goto L_2C1CB;
L_2C1C1:
  if (g.dobj() == 0xCC) goto L_2C230;
L_2C1CB:
  v7 = g.command(0x1F, g.dobj(), g.iobj());
  return v7;
L_2C1EA:
  if ((unsigned)(g.dobj()) < (unsigned)(0x42)) goto L_2C218;
  if ((unsigned)(g.dobj()) <= (unsigned)(0x42)) goto L_2C245;
  if ((unsigned)(g.dobj()) < (unsigned)(0x7F)) goto L_2C210;
  if ((unsigned)(g.dobj()) <= (unsigned)(0x80)) goto L_2C245;
  if ((unsigned)(g.dobj()) < (unsigned)(0xA3)) goto L_2C1CB;
  if ((unsigned)(g.dobj()) <= (unsigned)(0xA4)) goto L_2C245;
  goto L_2C1CB;
L_2C210:
  if (g.dobj() == 0x4C) goto L_2C245;
  goto L_2C1CB;
L_2C218:
  if ((unsigned)(g.dobj()) < (unsigned)(0x30)) goto L_2C228;
  if ((unsigned)(g.dobj()) <= (unsigned)(0x30)) goto L_2C245;
  if (g.dobj() == 0x3D) goto L_2C245;
  goto L_2C1CB;
L_2C228:
  if (g.dobj() == 0xD) goto L_2C245;
  goto L_2C1CB;
L_2C230:
  g.print(g.msg(3, 0x19));
  return 1;
L_2C245:
  r8 = g.po(5, g.subject());
  r9 = g.po(0x41, g.subject(), g.exe(Str::aStay).c_str());
  g.print(g.msg(3, 0x1A), r9, r8);
  return 1;
}

int verb_63_Draw(Game &g) {
  std::string r1, r2;
  r1 = g.po(0x44, g.subject(), g.exe(Str::aSheathe).c_str());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aStart_1).c_str());
  g.print(g.msg(3, 0x1B), r2, r1);
  return 1;
}

int verb_23_Drink(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x1C), r2, r1);
  return 1;
}

int verb_70_Drink_from(Game &g) {
  std::string r3, r4;
  int v1, v2;
  v1 = g.world().hasAttr(g.dobj(), 0xB);
  if (v1 == 0) goto L_2C359;
  v2 = g.world().hasAttr(g.dobj(), 0xC);
  if (v2 != 0) goto L_2C359;
  r3 = g.po(0x52, g.dobj(), g.exe(Str::aAre).c_str());
  g.print(g.exe(Str::aSnTOpen_1).c_str(), r3);
  goto L_2C37F;
L_2C359:
  r4 = g.po(0x51, g.subject(), g.exe(Str::aTake_1).c_str());
  g.print(g.msg(3, 0x1D), r4);
L_2C37F:
  return 1;
}

int verb_19_Eat(Game &g) {
  std::string r1, r2, r3, r4, r5;
  r1 = g.po(0x44, g.dobj(), g.exe(Str::aHave_2).c_str());
  r2 = g.po(0x54, g.subject(), g.exe(0xA4334).c_str());
  r3 = g.po(5, g.subject());
  r4 = g.po(2, g.dobj());
  r5 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x1E), r5, r4, r3, r2, r1);
  return 1;
}

int verb_09_Enter(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x1F), r2, r1);
  return 1;
}

int verb_18_Exit(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aAre).c_str());
  g.print(g.exe(Str::aSnTInS).c_str(), r2, r1);
  return 1;
}

int verb_38_Fill(Game &g) {
  std::string r1, r2;
  r1 = g.po(0x22, g.dobj());
  r2 = g.po(0x52, g.iobj(), g.exe(0xA4334).c_str());
  g.print(g.msg(3, 0x20), r2, r1);
  return 1;
}

int verb_74_Fill(Game &g) {
  std::string r1, r2;
  r1 = g.po(0x22, g.iobj());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aDecide_2).c_str());
  g.print(g.msg(3, 0x21), r2, r1);
  return 1;
}

int verb_39_Fish_in(Game &g) {
  std::string r1;
  r1 = g.po(0x41, g.subject(), g.exe(Str::aAre).c_str());
  g.print(g.msg(3, 0x22), r1);
  return 1;
}

int verb_40_Fix(Game &g) {
  std::string r1;
  r1 = g.po(0x52, g.dobj(), g.exe(0xA4334).c_str());
  g.print(g.msg(3, 0x23), r1);
  return 1;
}

int verb_69_Follow(Game &g) {
  std::string r1;
  r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x24), r1);
  return 1;
}

int verb_79_Gag(Game &g) {
  std::string r1;
  r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x25), r1);
  return 1;
}

int verb_11_Go_to(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x26), r2, r1);
  return 1;
}

int verb_41_Hug(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aGive_1).c_str());
  g.print(g.msg(3, 0x27), r2, r1);
  return 1;
}

int verb_42_Invoke(Game &g) {
  std::string r1, r2, r3;
  if (g.subject() != 9) goto L_2C648;
  g.print(g.msg(3, 0x28));
  goto L_2C6A1;
L_2C648:
  if (g.subject() == 3) goto L_2C680;
  r1 = g.po(4, g.subject());
  r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x29), r2, r1);
  return 1;
L_2C680:
  r3 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x2A), r3);
L_2C6A1:
  return 1;
}

int verb_43_Jump_over(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aJump).c_str());
  g.print(g.msg(3, 0x2B), r2, r1);
  return 1;
}

int verb_44_Kiss(Game &g) {
  std::string r1, r2, r3;
  r1 = g.po(4, g.dobj());
  r2 = g.po(0x11, g.dobj());
  r3 = g.po(0x51, g.subject(), g.exe(Str::aLean).c_str());
  g.print(g.msg(3, 0x2C), r3, r2, r1);
  return 1;
}

int verb_28_Knock_on(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aKnock).c_str());
  g.print(g.msg(3, 0x2D), r2, r1);
  return 1;
}

int verb_75_Lasso(Game &g) {
  std::string r1, r2, r3, r4;
  r1 = g.po(0x40, g.subject(), g.exe(Str::aMiss).c_str());
  r2 = g.po(2, g.dobj());
  r3 = g.po(0x40, g.subject(), g.exe(Str::aToss).c_str());
  r4 = g.po(0x51, g.subject(), g.exe(0xA43AC).c_str());
  g.print(g.msg(3, 0x30), r4, r3, r2, r1);
  return 1;
}

int verb_71_Lean_on(Game &g) {
  std::string r1, r2, r3;
  r1 = g.po(0x40, g.subject(), g.exe(Str::aStand).c_str());
  r2 = g.po(2, g.dobj());
  r3 = g.po(0x51, g.subject(), g.exe(Str::aLean).c_str());
  g.print(g.msg(3, 0x31), r3, r2, r1);
  return 1;
}

int verb_78_Lie_on(Game &g) {
  g.print(g.msg(3, 0x32));
  return 1;
}

int verb_53_Lift(Game &g) {
  std::string r1, r2, r3, r4, r5, r6;
  r1 = g.po(6, g.dobj());
  r2 = g.po(0x44, g.subject(), g.exe(Str::aPut_1).c_str());
  r3 = g.po(0x44, g.subject(), g.exe(Str::aAre).c_str());
  r4 = g.po(0x40, g.subject(), g.exe(Str::aDiscover).c_str());
  r5 = g.po(2, g.dobj());
  r6 = g.po(0x51, g.subject(), g.exe(Str::aStart_1).c_str());
  g.print(g.msg(3, 0x33), r6, r5, r4, r3, r2, r1);
  return 1;
}

int verb_45_Light(Game &g) {
  std::string r1, r2, r3, r5;
  int v4;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(0xA4330).c_str());
  g.print(g.exe(Str::aSToLightS).c_str(), r2, r1);
  if (g.iobj() == 0) goto L_2C9F2;
  r3 = g.po(2, g.iobj());
  g.print(g.exe(Str::aWithS).c_str(), r3);
  goto L_2CA16;
L_2C9F2:
  v4 = (g.world().location(0x20) == g.subject());
  if (v4 == 0) goto L_2CA16;
  g.print(g.msg(3, 0x34));
L_2CA16:
  r5 = g.po(4, g.subject());
  g.print(g.msg(3, 0x35), r5);
  return 1;
}

int verb_27_Light(Game &g) {
  std::string r1, r2, r3, r5;
  int v4;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(0xA4330).c_str());
  g.print(g.exe(Str::aSToLightS).c_str(), r2, r1);
  if (g.iobj() == 0) goto L_2CAAA;
  r3 = g.po(2, g.iobj());
  g.print(g.exe(Str::aWithS).c_str(), r3);
  goto L_2CACE;
L_2CAAA:
  v4 = (g.world().location(0x20) == g.subject());
  if (v4 == 0) goto L_2CACE;
  g.print(g.msg(3, 0x34));
L_2CACE:
  r5 = g.po(4, g.subject());
  g.print(g.msg(3, 0x35), r5);
  return 1;
}

int verb_46_Listen_to(Game &g) {
  std::string r1, r2;
  r1 = g.po(0x40, g.subject(), g.exe(Str::aHear_0).c_str());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aStop).c_str());
  g.print(g.msg(3, 0x36), r2, r1);
  return 1;
}

int verb_47_Mix(Game &g) {
  std::string r1;
  r1 = g.po(0x41, g.subject(), g.exe(0xA4334).c_str());
  g.print(g.msg(3, 0x37), r1);
  return 1;
}

int verb_48_Mold(Game &g) {
  std::string r1, r2, r3;
  if (g.subject() == 0) goto L_2CB83;
  if (g.subject() != 3) goto L_2CBA6;
L_2CB83:
  r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x38), r1);
  goto L_2CBDB;
L_2CBA6:
  r2 = g.po(5, g.dobj());
  r3 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x39), r3, r2);
L_2CBDB:
  return 1;
}

int verb_25_Move(Game &g) {
  std::string r1;
  r1 = g.po(0x52, g.dobj(), g.exe(0xA4334).c_str());
  g.print(g.exe(Str::aSnTBudge).c_str(), r1);
  return 1;
}

int verb_64_Oil(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aPour_0).c_str());
  g.print(g.msg(3, 0x3A), r2, r1);
  return 1;
}

int verb_68_Pick(Game &g) {
  int v1;
  v1 = g.command(1, g.dobj(), g.iobj());
  return v1;
}

int verb_49_Pour(Game &g) {
  std::string r1, r2;
  r1 = g.po(0x44, g.subject(), g.exe(Str::aHave_2).c_str());
  r2 = g.po(1, g.subject());
  g.print(g.msg(3, 0x3B), r2, r1);
  return 1;
}

int verb_50_Pry(Game &g) {
  std::string r1, r2, r3;
  r1 = g.po(0x40, g.subject(), g.exe(Str::aMeet).c_str());
  r2 = g.po(2, g.dobj());
  r3 = g.po(0x51, g.subject(), g.exe(Str::aAttempt).c_str());
  g.print(g.msg(3, 0x3C), r3, r2, r1);
  return 1;
}

int verb_29_Pull(Game &g) {
  std::string r1;
  r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x3D), r1);
  return 1;
}

int verb_77_Pump(Game &g) {
  std::string r1;
  r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x3E), r1);
  return 1;
}

int verb_26_Push(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aPush_0).c_str());
  g.print(g.msg(3, 0x3F), r2, r1);
  return 1;
}

int verb_51_Put_out(Game &g) {
  std::string r2, r3, r5;
  int v1;
  v1 = g.world().hasAttr(g.dobj(), 9);
  if (v1 == 0) goto L_2CEF5;
  r2 = g.po(2, g.dobj());
  r3 = g.po(0x51, g.subject(), g.exe(Str::aPut_1).c_str());
  g.print(g.exe(Str::aSOutS).c_str(), r3, r2);
  g.world().clearAttr(g.dobj(), 9);
  goto L_2CF1B;
L_2CEF5:
  r5 = g.po(0x52, g.dobj(), g.exe(Str::aAre).c_str());
  g.print(g.exe(Str::aSnTLit).c_str(), r5);
L_2CF1B:
  return 1;
}

int verb_13_Read(Game &g) {
  std::string r1, r2, r3;
  r1 = g.po(0x40, g.subject(), g.exe(Str::aLearn).c_str());
  r2 = g.po(2, g.dobj());
  r3 = g.po(0x51, g.subject(), g.exe(Str::aScan).c_str());
  g.print(g.msg(3, 0x40), r3, r2, r1);
  return 1;
}

int verb_52_Ring(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aRing_0).c_str());
  g.print(g.msg(3, 0x42), r2, r1);
  return 1;
}

int verb_54_Search(Game &g) {
  g.print(g.msg(3, 0x43));
  return 1;
}

int verb_22_Shoot(Game &g) {
  int v1;
  v1 = g.carrier(g.iobj());
  if (v1 == 0) goto L_2D1C4;
  g.print(g.msg(3, 0x48));
  goto L_2D1D1;
L_2D1C4:
  g.print(g.msg(3, 0x49));
L_2D1D1:
  return 1;
}

int verb_55_Sit_on(Game &g) {
  std::string r1, r2, r3;
  r1 = g.po(0x40, g.subject(), g.exe(Str::aStand).c_str());
  r2 = g.po(2, g.dobj());
  r3 = g.po(0x51, g.subject(), g.exe(0xA4468).c_str());
  g.print(g.msg(3, 0x4A), r3, r2, r1);
  return 1;
}

int verb_56_Smell(Game &g) {
  std::string r1, r2, r3;
  r1 = g.po(6, g.dobj());
  r2 = g.po(1, g.subject());
  r3 = g.po(0x12, g.dobj());
  g.print(g.msg(3, 0x4B), r3, r2, r1);
  return 1;
}

int verb_73_Swing_from(Game &g) {
  std::string r1;
  r1 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x4C), r1);
  return 1;
}

int verb_57_Tear(Game &g) {
  std::string r1;
  r1 = g.po(0x41, g.subject(), g.exe(Str::aAre).c_str());
  g.print(g.msg(3, 0x4D), r1);
  return 1;
}

int verb_30_Throw(Game &g) {
  std::string r1, r2, r3, r4, r5, r6;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x44, g.subject(), g.exe(Str::aKeep).c_str());
  r3 = g.po(4, g.subject());
  r4 = g.po(2, g.iobj());
  r5 = g.po(2, g.dobj());
  r6 = g.po(0x51, g.subject(), g.exe(Str::aThink_0).c_str());
  g.print(g.msg(3, 0x4E), r6, r5, r4, r3, r2, r1);
  return 1;
}

int verb_58_Touch(Game &g) {
  std::string r1, r2, r3, r4;
  r1 = g.po(4, g.subject());
  r2 = g.po(0x44, g.dobj(), g.exe(Str::aFeel).c_str());
  r3 = g.po(2, g.dobj());
  r4 = g.po(0x51, g.subject(), g.exe(Str::aTouch_0).c_str());
  g.print(g.msg(3, 0x4F), r4, r3, r2, r1);
  return 1;
}

int verb_21_Tie(Game &g) {
  std::string r1;
  if ((unsigned)(g.iobj()) < (unsigned)(0x212)) goto L_2D419;
  if ((unsigned)(g.iobj()) > (unsigned)(0x215)) goto L_2D419;
  r1 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x50), r1);
  return 1;
L_2D419:
  g.print(g.msg(3, 0x51));
  return 1;
}

int verb_59_Turn(Game &g) {
  std::string r1, r2, r3, r4;
  r1 = g.po(6, g.dobj());
  r2 = g.po(0x40, g.subject(), g.exe(Str::aTurn_0).c_str());
  r3 = g.po(2, g.dobj());
  r4 = g.po(0x51, g.subject(), g.exe(Str::aTurn_0).c_str());
  g.print(g.msg(3, 0x52), r4, r3, r2, r1);
  return 1;
}

int verb_60_Unlock(Game &g) {
  std::string r2, r3, r4;
  int v1;
  v1 = g.world().hasAttr(g.dobj(), 0xE);
  if (v1 != 0) goto L_2D4D6;
  r2 = g.po(0x12, g.dobj());
  g.print(g.msg(3, 0x53), r2);
  goto L_2D510;
L_2D4D6:
  r3 = g.po(2, g.dobj());
  r4 = g.po(0x51, g.subject(), g.exe(0xA4334).c_str());
  g.print(g.msg(3, 0x54), r4, r3);
L_2D510:
  return 1;
}

int verb_20_Use(Game &g) {
  std::string r1, r2;
  r1 = g.po(2, g.dobj());
  r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x55), r2, r1);
  return 1;
}

int verb_76_Wade_in(Game &g) {
  std::string r1, r2;
  r1 = g.po(0x22, g.dobj());
  r2 = g.po(0x51, g.subject(), g.exe(Str::aHave_2).c_str());
  g.print(g.msg(3, 0x56), r2, r1);
  return 1;
}

int verb_17_Wear(Game &g) {
  std::string r3, r4, r8, r9, r10;
  int v1, v2, v5, v6;
  v1 = g.carrier(g.dobj());
  if (v1 == 0) goto L_2D68B;
  v2 = g.inSlot(g.dobj(), g.subject(), 1);
  if (v2 != 0) goto L_2D649;
  r3 = g.po(2, g.dobj());
  r4 = g.po(0x51, g.subject(), g.exe(Str::aPut_1).c_str());
  g.print(g.exe(Str::aSOnS).c_str(), r4, r3);
  g.moveObject(g.dobj(), g.subject(), 1);
  v6 = g.world().defaultVerb(g.dobj());
  if (v6 != 0x11) goto L_2D683;
  g.world().setDefaultVerb(g.dobj(), 0xE);
  goto L_2D683;
L_2D649:
  r8 = g.po(2, g.dobj());
  r9 = g.po(0x51, g.subject(), g.exe(Str::aAre).c_str());
  g.print(g.msg(3, 0x57), r9, r8);
L_2D683:
  return 1;
L_2D68B:
  r10 = g.po(2, g.dobj());
  g.print(g.msg(3, 0x58), r10);
  return 1;
}

int verb_61_Write_in(Game &g) {
  std::string r1, r2, r5;
  int v3, v4;
  if (g.dobj() != 0x30) goto L_2D72C;
  if (g.subject() == 3) goto L_2D705;
  r1 = g.po(4, g.subject());
  r2 = g.po(0x11, g.subject());
  g.print(g.msg(3, 0x59), r2, r1);
  return 1;
L_2D705:
  g.print(g.msg(3, 0x5A));
  g.delay(0, 0x30, 0);
  v4 = g.command(0xD, 0x30, 0);
  goto L_2D76C;
L_2D72C:
  if (g.subject() == 3) goto L_2D75F;
  r5 = g.po(0x51, g.subject(), g.exe(0xA4334).c_str());
  g.print(g.msg(3, 0x5B), r5);
  return 1;
L_2D75F:
  g.print(g.msg(3, 0x5C));
L_2D76C:
  return 1;
}

// Take (0x2B614)
static int verb_01_Take(Game &g) {
	World &w = g.world();
	int d = g.dobj();
	int fit = g.canTake(d, 3, 0);
	if (fit == 1) {
		g.print(g.msg(2, 0x22), g.po(2, d));
		return 1;
	}
	if (fit == 2) {
		std::string r3 = g.po(0x22, d);
		std::string r4 = g.po(0x11, g.subject());
		g.print(g.exe(Str::aSCanTTakeS), r4, r3);
		return 1;
	}
	if (w.hasAttr(d, 0xA)) {
		int loc = w.location(d);
		if (loc == 3) {
			std::string r7 = g.po(0x22, d);
			std::string r8 = g.po(0x51, g.subject(), g.exe(Str::aAre_0).c_str());
			g.print(g.exe(Str::aSHoldingS), r8, r7);
			return 1;
		}
		std::string r9 = g.po(2, d);
		std::string r10 = g.po(0x51, g.subject(), g.exe(Str::aTake_0).c_str());
		g.print(g.exe(Str::aSS_2), r10, r9);
		if (loc && loc != g.currentRoom())
			g.print(g.exe(Str::aFromS), g.po(2, loc));
		g.print(".");
		g.moveObject(d, g.subject(), 0);
		g.addScore(w.points(d), 1, 0);
		w.setPoints(d, 0);
		w.setAttr(d, 5);
		return 1;
	}
	if (w.type(d) == kCharacter)
		g.print(g.msg(2, 0x24), g.po(0x12, d));
	else
		g.print(g.msg(2, 0x25), g.po(0x11, g.subject()), g.po(2, d));
	return 1;
}

// Remove (0x2CF80)
static int verb_14_Remove(Game &g) {
	World &w = g.world();
	int d = g.dobj();
	if (!g.carrier(d))
		return g.command(1, d, g.iobj());
	if (g.inSlot(d, 3, 1)) {
		g.print(g.exe(Str::aYouRemoveS), g.po(2, d));
		g.moveObject(d, 3, 0);
		if (w.defaultVerb(d) == 0xE)
			w.setDefaultVerb(d, 0x11);
	} else {
		std::string r7 = g.po(2, d);
		std::string r8 = g.po(0x51, g.subject(), g.exe(Str::aAre).c_str());
		g.print(g.msg(3, 0x41), r8, r7);
	}
	return 1;
}

// ---- hand-written ------------------------------------------------------------------------------------------------------------------------
// The common pre-check (sub_1E110 and the blocks it jumps into, which live inside the Take / Put / Give / ... handlers in the original): by verb, the
// requirements that the actor holds what the command uses. Returns 1 when it printed a refusal.

static int actorOrJak(Game &g) { return g.subject() ? g.subject() : 3; }

static bool within(Game &g, int obj, int ancestor) { return g.world().isWithin(obj, ancestor); }

static int notHolding(Game &g, int obj) {
	std::string r1 = g.po(0x22, obj);
	std::string r2 = g.po(0x52, g.subject(), g.exe(Str::aAre).c_str());
	g.print(g.exe(Str::aSnTHoldingS), r2, r1);
	return 1;
}

// the dobj must be held (unless it is the special object 0x1FC)
static int needDobj(Game &g) {
	if (g.dobj() == 0x1FC || g.world().location(g.dobj()) == g.subject())
		return 0;
	return notHolding(g, g.dobj());
}

// the iobj must be held (except 0x1F6, 0x1F8 and 0x1FC)
static int needIobj(Game &g) {
	int i = g.iobj();
	if (i == 0x1F6 || i == 0x1F8 || i == 0x1FC || g.world().location(i) == g.subject())
		return 0;
	return notHolding(g, i);
}

// Open / Close: somebody else carries the dobj and the actor does not have it in reach
static int needReach(Game &g, int message) {
	int a = actorOrJak(g);
	if (g.carrier(g.dobj()) && !within(g, g.dobj(), a)) {
		std::string r3 = g.po(0x22, g.iobj());
		std::string r4 = g.po(4, g.subject());
		std::string r5 = g.po(2, g.dobj());
		std::string r6 = g.po(0x11, g.subject());
		g.print(g.msg(2, message), r6, r5, r4, r3);
		return 1;
	}
	return 0;
}

// Give / Show: the actor must have the dobj, and cannot give it to itself
static int needHeldToGive(Game &g) {
	int a = actorOrJak(g);
	if (!within(g, g.dobj(), a)) {
		std::string r8 = g.po(2, g.dobj());
		std::string r9 = g.po(0x51, g.subject(), g.exe(Str::aAre_0).c_str());
		g.print(g.msg(2, 3), r9, r8);
		return 1;
	}
	if (g.subject() == g.iobj() && g.world().location(g.dobj()) == g.subject()) {
		std::string r11 = g.po(2, g.dobj());
		std::string r12 = g.po(0x40, g.subject(), g.exe(Str::aHave_1).c_str());
		std::string r13 = g.po(0x11, g.subject());
		g.print(g.exe(Str::aSAlreadySS), r13, r12, r11);
		return 1;
	}
	return 0;
}

// Take
static int checkTake(Game &g) {
	int d = g.dobj();
	if (g.world().location(d) == g.subject()) {
		std::string r2 = g.po(2, d);
		std::string r3 = g.po(0x40, g.subject(), g.exe(Str::aHave_1).c_str());
		std::string r4 = g.po(0x11, g.subject());
		g.print(g.exe(Str::aSAlreadySS), r4, r3, r2);
		return 1;
	}
	if (!g.carrier(d))
		return 0;
	if (g.world().location(d) == 3) {
		int was = g.subject();
		g.setSubject(3);
		return g.command(10, d, was);
	}
	if (g.world().hasAttr(d, 0x10)) {
		int loc = g.world().location(d);
		std::string r9 = g.po(2, d);
		std::string r11 = g.po(4, loc);
		std::string r13 = g.po(0x11, loc);
		g.print(g.msg(2, 0x21), r13, r11, r9);
		return 1;
	}
	return 0;
}

// Put on / in
static int checkPut(Game &g) {
	World &w = g.world();
	int ecx = (w.hasAttr(g.iobj(), 0xB) || w.hasAttr(g.iobj(), 1) || w.type(g.iobj()) == kCharacter) ? 'i' : 'o';
	int d = g.dobj(), i = g.iobj();
	if (w.type(d) == kCharacter) {
		if (w.hasAttr(d, 8)) {
			std::string r4 = g.po(0x44, d, g.exe(Str::aWant).c_str());
			std::string r5 = g.po(0x52, d, g.exe(Str::aAre_0).c_str());
			g.print(g.msg(2, 0x16), r5, r4);
		} else {
			g.print(g.msg(2, 0x17));
		}
		return 1;
	}
	if ((d == 0x155 && i == 0x154) || (d == 0x1FC && i == 0x207))
		return 0;
	if (within(g, d, actorOrJak(g)))
		return 0;
	std::string r7 = g.po(0x22, i);
	std::string r8 = g.po(6, d);
	std::string r9 = g.po(4, g.subject());
	std::string r10 = g.po(2, d);
	std::string r11 = g.po(0x11, g.subject());
	g.print(g.msg(2, 0x18), r11, r10, r9, r8, std::string(1, (char)ecx), r7);
	return 1;
}

// Move with: the actor must hold the iobj, with a few exceptions of the story
static int checkMoveWith(Game &g) {
	int room = g.currentRoom(), d = g.dobj(), i = g.iobj();
	if (g.world().location(i) == g.subject())
		return 0;
	if (room == 0x62 && d == 0x65 && i == 4)
		return 0;
	if ((room == 0x204 || room == 0x1F9) && d == 0x1FC && i == 9)
		return 0;
	if (room == 0x262 && !g.carrier(d) && i == 5)
		return 0;
	return notHolding(g, i);
}

// Lasso with
static int checkLasso(Game &g) {
	if (g.iobj() != 0x43) {
		std::string r27 = g.po(0x23, g.iobj());
		std::string r28 = g.po(0x11, g.subject());
		g.print(g.msg(3, 0x2E), r28, r27);
		return 1;
	}
	if (g.world().location(g.iobj()) == g.subject())
		return 0;
	std::string r30 = g.po(0x51, g.subject(), g.exe(0xA4334).c_str());
	g.print(g.msg(3, 0x2F), r30);
	return 1;
}

// Shoot at: the arrows (object 0xE) must be in Jak's hands, only Shella (4) shoots, and not at the headquarters
static int checkShoot(Game &g) {
	int room = g.currentRoom(), i = g.iobj();
	if (g.world().location(0xE) == 3) {
		g.print(g.msg(3, 0x44));
		return 1;
	}
	if (g.subject() != 4) {
		std::string r36 = g.po(0x44, g.subject(), g.exe(Str::aAre).c_str());
		std::string r37 = g.po(0x51, g.subject(), g.exe(0xA4334).c_str());
		g.print(g.msg(3, 0x45), r37, r36);
		return 1;
	}
	if (i == 0xE7 || i == 0x102 || i == 0x166 || i == 0xAE)
		return 0;
	if (room == 0x190 || room == 0x1A5) {
		g.print(g.msg(3, 0x46));
		return 1;
	}
	if (g.world().hasAttr(room, 0x12))
		return 0;
	g.print(g.msg(3, 0x47));
	return 1;
}

static int commonCheck(Game &g) {
	switch (g.verb()) {
	case 1: return checkTake(g);
	case 2: return checkPut(g);
	case 4: return needReach(g, 0x11);
	case 5: return needReach(g, 1);
	case 10: case 24: return needHeldToGive(g);
	case 21: case 30: case 42: case 49: case 62: case 72: case 74: return needDobj(g);
	case 22: return checkShoot(g);
	case 25: return checkMoveWith(g);
	case 27: case 31: case 34: case 37: case 39: case 50: case 60: case 64: case 65: return needIobj(g);
	case 75: return checkLasso(g);
	default: return 0;
	}
}

// Wait: rest until the next queued event that concerns this room is due, five turns when there is none
int verb_15_Wait(Game &g) {
	const uint32 id = g.rd32(0xC474C), room = g.rd16(0xC4750);
	int turns = 0;
	for (int i = 0; i < (int)g.rd32(0xADDEC) && !turns; i++)
		if (g.rd8(0xCCBB8 + 3 * i) == (id & 0xFF) && (room == 0 || (int)room == g.currentRoom()))
			turns = (int16_t)g.rd16(0xCCBB9 + 3 * i) + 1;
	if (!turns)
		turns = 5;
	g.wr32(0xADEA8, 0);
	std::string r1 = g.po(0x51, g.subject(), g.exe(Str::aRest).c_str());
	g.print(g.exe(Str::aSAWhile).c_str(), r1);
	advance_time_(g, 1, (uint32_t)turns, 0, (uint32_t)turns, 0);
	return 1;
}

// Put on / in: the default only says why it cannot be done; whatever can really be put somewhere has a handler of its own
int verb_02_Put(Game &g) {
	World &w = g.world();
	const int actor = g.subject() ? g.subject() : 3, d = g.dobj(), i = g.iobj();
	const std::string on(1, w.hasAttr(i, 0xB) || w.hasAttr(i, 1) ? 'i' : 'o');
	if (w.hasAttr(d, 0x10)) {
		std::string obj = g.po(0x22, d);
		if (g.subject() == 3)
			g.print(g.msg(2, 0x4), obj);
		else
			g.print(g.msg(2, 0x5), g.po(0x11, g.subject()), obj);
	} else if (!w.isWithin(d, actor)) {
		if (actor == 3)
			g.print(g.msg(2, 0x19), g.po(2, d));
		else
			g.print(g.msg(2, 0x1A), g.str(object_get_display_name_(g, (uint32_t)actor, 0)), g.po(2, d));
	} else if (!w.hasAttr(d, 0xA)) {
		std::string r1 = g.po(2, i), r2 = g.po(2, d), r3 = g.po(0x12, g.subject());
		g.print(g.msg(2, 0x1B), r3, r2, on, r1);
	} else if (w.type(i) == kRoom) {
		std::string r1 = g.po(2, d), r2 = g.po(4, g.subject()), r3 = g.po(0x11, g.subject()), r4 = g.po(0x12, i);
		g.print(g.msg(2, 0x1C), r4, r3, r2, r1);
	} else if (w.hasAttr(i, 0xB) && !w.hasAttr(i, 0xC)) {
		g.print(g.exe(Str::aSnTOpen_0).c_str(), g.po(0x52, i, g.exe(Str::aAre_0).c_str()));
	} else if (i >= 0x212 && i <= 0x215) {
		std::string r1 = g.po(6, d), r2 = g.po(2, d);
		g.print(g.msg(2, 0x1D), r2, r1);
	} else {
		const int s = g.subject();
		std::string r1 = g.po(6, d), r2 = g.po(0x40, s, g.exe(Str::aRetrieve).c_str()), r3 = g.po(6, d), r4 = g.po(4, s),
		            r5 = g.po(0x40, s, g.exe(Str::aDecide_3).c_str()), r6 = g.po(2, i), r8 = g.po(2, d), r9 = g.po(0x51, s, g.exe(Str::aStart_0).c_str());
		g.print(g.msg(2, 0x20), r9, r8, on, r6, r5, r4, r3, r2, r1);
	}
	return 1;
}

void registerVerbs(Game &g) {
	g.setVerbDefault(2, verb_02_Put);
	g.setVerbDefault(15, verb_15_Wait);
	g.setVerbDefault(1, verb_01_Take);
	g.setVerbDefault(16, verb_16);
	g.setVerbDefault(5, verb_05_Close);
	g.setVerbDefault(10, verb_10_Give);
	g.setVerbDefault(24, verb_24_Show);
	g.setVerbDefault(7, verb_07_Look);
	g.setVerbDefault(3, verb_03_Look_at);
	g.setVerbDefault(4, verb_04_Open);
	g.setVerbDefault(6, verb_06_Talk_to);
	g.setVerbDefault(62, verb_62_Attach);
	g.setVerbDefault(31, verb_31_Attack);
	g.setVerbDefault(80, verb_31_Attack);       // Kill is another word for Attack
	g.setVerbDefault(32, verb_32_Break);
	g.setVerbDefault(33, verb_33_Burn);
	g.setVerbDefault(34, verb_34_Carve);
	g.setVerbDefault(72, verb_72_Cast);
	g.setVerbDefault(65, verb_65_Catch);
	g.setVerbDefault(8, verb_08_Climb);
	g.setVerbDefault(66, verb_66_Climb_in);
	g.setVerbDefault(67, verb_67_Climb_on);
	g.setVerbDefault(35, verb_35_Cook);
	g.setVerbDefault(36, verb_36_Cross);
	g.setVerbDefault(37, verb_37_Cut);
	g.setVerbDefault(63, verb_63_Draw);
	g.setVerbDefault(23, verb_23_Drink);
	g.setVerbDefault(70, verb_70_Drink_from);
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
	g.setVerbDefault(42, verb_42_Invoke);
	g.setVerbDefault(43, verb_43_Jump_over);
	g.setVerbDefault(44, verb_44_Kiss);
	g.setVerbDefault(28, verb_28_Knock_on);
	g.setVerbDefault(75, verb_75_Lasso);
	g.setVerbDefault(71, verb_71_Lean_on);
	g.setVerbDefault(78, verb_78_Lie_on);
	g.setVerbDefault(53, verb_53_Lift);
	g.setVerbDefault(45, verb_45_Light);
	g.setVerbDefault(27, verb_27_Light);
	g.setVerbDefault(46, verb_46_Listen_to);
	g.setVerbDefault(47, verb_47_Mix);
	g.setVerbDefault(48, verb_48_Mold);
	g.setVerbDefault(25, verb_25_Move);
	g.setVerbDefault(64, verb_64_Oil);
	g.setVerbDefault(68, verb_68_Pick);
	g.setVerbDefault(49, verb_49_Pour);
	g.setVerbDefault(50, verb_50_Pry);
	g.setVerbDefault(29, verb_29_Pull);
	g.setVerbDefault(77, verb_77_Pump);
	g.setVerbDefault(26, verb_26_Push);
	g.setVerbDefault(51, verb_51_Put_out);
	g.setVerbDefault(13, verb_13_Read);
	g.setVerbDefault(14, verb_14_Remove);
	g.setVerbDefault(52, verb_52_Ring);
	g.setVerbDefault(54, verb_54_Search);
	g.setVerbDefault(22, verb_22_Shoot);
	g.setVerbDefault(55, verb_55_Sit_on);
	g.setVerbDefault(56, verb_56_Smell);
	g.setVerbDefault(73, verb_73_Swing_from);
	g.setVerbDefault(57, verb_57_Tear);
	g.setVerbDefault(30, verb_30_Throw);
	g.setVerbDefault(58, verb_58_Touch);
	g.setVerbDefault(21, verb_21_Tie);
	g.setVerbDefault(59, verb_59_Turn);
	g.setVerbDefault(60, verb_60_Unlock);
	g.setVerbDefault(20, verb_20_Use);
	g.setVerbDefault(76, verb_76_Wade_in);
	g.setVerbDefault(17, verb_17_Wear);
	g.setVerbDefault(61, verb_61_Write_in);
	g.setCommonCheck(commonCheck);
}

} // namespace Shannara
