"""Writes the strings of the database (address, text) to build/tww/strings.txt (a first look for names that are registered with Lua)."""
import idautils

with open(r"C:\dev\visionnaire\build\tww\strings.txt", "w") as out:
    for item in idautils.Strings():
        out.write("0x%x %s\n" % (item.ea, str(item).replace("\n", "\n")))

print("strings done")
