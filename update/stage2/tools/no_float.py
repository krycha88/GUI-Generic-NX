# Stage2 does not format or parse floats; drop the forced float support of
# printf/scanf that the Arduino core links in by default.
Import("env")

flags = list(env["LINKFLAGS"])
result = []
i = 0
while i < len(flags):
    if flags[i] == "-u" and i + 1 < len(flags) and flags[i + 1] in ("_printf_float", "_scanf_float"):
        i += 2
        continue
    result.append(flags[i])
    i += 1
env.Replace(LINKFLAGS=result)
