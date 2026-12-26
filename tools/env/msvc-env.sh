# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# Source this from Git Bash on Windows to get the MSVC x64 compiler (cl, link) into the current shell:
#   source tools/env/msvc-env.sh
# Does nothing when cl is already on PATH or when not on Windows.

# The folders of a PATH that are not in ours yet, each with a colon behind it. Repeating the others makes PATH
# longer than the 8191 characters that batch files can handle, as Qt's build tools use them.
tg_new_folders() {
  local folder folders result=
  IFS=: read -ra folders <<< "$1"
  for folder in "${folders[@]}"; do
    [[ -z "$folder" || ":$PATH:$result" == *":$folder:"* ]] || result+="$folder:"
  done
  echo "$result"
}

tg_msvc_env() {
  command -v cl >/dev/null 2>&1 && return 0
  case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) ;; *) return 0 ;; esac

  local vswhere="/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe"
  [[ -x "$vswhere" ]] || { echo "msvc-env: vswhere.exe not found (install Visual Studio 2022 with C++)" >&2; return 1; }
  local vs
  vs="$("$vswhere" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 \
        -property installationPath | tr -d '\r')"
  [[ -n "$vs" ]] || { echo "msvc-env: no Visual Studio with the C++ x64 tools" >&2; return 1; }

  # Git Bash cannot pass variables with parentheses such as ProgramFiles(x86), which vcvars needs, so a
  # small batch file restores them before calling vcvars64 and prints the resulting environment.
  local bat
  bat="$(mktemp -t tg-vcvars-XXXXXX).bat"
  printf '@set "ProgramFiles(x86)=C:\\Program Files (x86)"\r\n@set "CommonProgramFiles(x86)=C:\\Program Files (x86)\\Common Files"\r\n@set "PATH=%%PATH%%;C:\\Program Files (x86)\\Microsoft Visual Studio\\Installer"\r\n@call "%s\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\r\n@set\r\n' \
    "$vs" > "$bat"

  local line name value added
  while IFS= read -r line; do
    line="${line%$'\r'}"
    name="${line%%=*}"; value="${line#*=}"
    case "$name" in
      PATH|Path) added="$(tg_new_folders "$(cygpath -u -p "$value")")"; export PATH="$added$PATH" ;;
      INCLUDE|LIB|LIBPATH|VCINSTALLDIR|VCToolsInstallDir|VCToolsVersion|WindowsSdkDir|WindowsSDKVersion|\
      WindowsSdkBinPath|UniversalCRTSdkDir|UCRTVersion|VSINSTALLDIR|VisualStudioVersion|Platform|\
      VSCMD_ARG_TGT_ARCH|VSCMD_ARG_HOST_ARCH|DevEnvDir)
        export "$name=$value" ;;
    esac
  done < <(cmd //c "$(cygpath -w "$bat")")
  rm -f "$bat"
  command -v cl >/dev/null 2>&1 || { echo "msvc-env: vcvars64 did not provide cl" >&2; return 1; }
}

tg_msvc_env
