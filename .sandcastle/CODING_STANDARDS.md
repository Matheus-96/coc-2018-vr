# Coding standards

- Code, comments and commit messages in English. Documents, issues and reports in Portuguese. Text that the mod shows in the game in English.
- C++ for the plugin, built with the Visual Studio tools already installed (MSVC, CMake and Ninja). Do not add a dependency without saying why in the report.
- Keep logic that does not need the game (math, state detection, configuration) apart from UEVR and Unreal calls, with tests that run without the game.
- Never assume that an object, class or function of the game exists: check, write one line to the log, and leave the game's normal behaviour in place.
- Do not search for objects or write to the log every frame.
- Anything that lowers image quality, or changes how the game plays, has an option in the configuration file.
- No hand is fixed as the weapon hand. Use "main hand" and "other hand", taken from the configuration.
- Comments explain why, not what. No commented-out code.
