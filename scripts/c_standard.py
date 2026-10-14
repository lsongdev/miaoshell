# Set C11 and strict warnings for project C files only, after Arduino setup.
# The Arduino core and its C++ compilation settings remain unchanged.
Import("projenv")
projenv.Replace(CFLAGS=[flag for flag in projenv.get("CFLAGS", [])
                       if not str(flag).startswith("-std=")])
projenv.Append(CFLAGS=["-std=gnu11", "-Wall", "-Wextra", "-Werror"])
