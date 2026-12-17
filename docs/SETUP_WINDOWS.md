# Windows setup for complete beginners

"Terminal" below means **PowerShell** unless stated. Open it with the Start menu, type `PowerShell`,
press Enter. Paste with right-click, then press Enter.

## 1. Install Visual Studio Code extensions
Open VS Code, press `Ctrl+Shift+X`, then install **C/C++** (Microsoft) and **CMake Tools** (Microsoft).

## 2. Install the compiler, CMake and Ninja (MSYS2)
1. Download the installer from msys2.org and install to the default `C:\msys64`.
2. Start menu, open **MSYS2 UCRT64** (not PowerShell) and run:
```bash
pacman -Syu
```
If the window closes, open it again, then run:
```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
```

## 3. Install Git
Download "Git for Windows" from git-scm.com and accept the defaults.

## 4. Add the compiler to PATH
1. Start menu, type **environment variables**, open **Edit the system environment variables**.
2. **Environment Variables...**, select **Path** under *User variables*, **Edit**, **New**.
3. Enter `C:\msys64\ucrt64\bin`, then press OK on all windows.
4. Close and reopen VS Code and PowerShell.

## 5. Verify (PowerShell)
```powershell
gcc --version
cmake --version
ninja --version
git --version
```
Each should print a version. "not recognized" means step 4 needs checking.

## 6. Open the project
Unzip `line-chat.zip`, for example into `Documents`. In VS Code: **File > Open Folder**, choose
`line-chat` (the folder containing `CMakeLists.txt`), and trust it. Open VS Code's terminal with
`Ctrl+Shift+`` ` (backtick). All commands below go there.

## 7. Compile
```powershell
cmake -S . -B build -G Ninja
cmake --build build
```
(If CMake Tools asks for a kit, choose the GCC under `ucrt64`.)

## 8. Run the server
```powershell
.\build\bin\chat_server.exe
```
Leave it running. If Windows Firewall asks, the default local address does not need public access.

## 9. Run several clients
Click **+** in the terminal panel for each new terminal:
```powershell
.\build\bin\chat_client.exe --nick alice
.\build\bin\chat_client.exe --nick bob
```
Type a message and press Enter. `/quit` leaves. For the graphical client:
```powershell
.\build\bin\chat_gui.exe
```
Press **Start local server** (only if none is running), type a name, press **Connect**.

## 10. Run the tests
Stop nothing first; tests use their own free ports.
```powershell
ctest --test-dir build --output-on-failure
```
Expected last lines: `100% tests passed, 0 tests failed out of 2`.

## Common problems
- **"cannot open output file ... exe"**: the program is still running. Stop it (`Ctrl+C`) and rebuild.
- **"cannot listen"**: another server uses the port. Add `--port 5600` to server and clients.
- **Stale CMake settings**: delete the `build` folder and run step 7 again.
