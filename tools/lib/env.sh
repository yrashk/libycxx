# libycxx test scripts: toolchain and lit discovery (POSIX sh; Linux and macOS). Source it:
#   . "$repo/tools/lib/env.sh"
#
#   ycxx_env_load    when the YCXX_* compiler variables are not set (no activate.sh in this
#                    shell), take them from the toolchains.env that tools/toolchain/provision
#                    writes; variables already set win
#   ycxx_lit_cmd     sets ycxx_lit to the command that runs lit:
#                      $YCXX_LIT if set (a command line, e.g. "lit" or "python3 -m lit");
#                      else uvx with lit pinned to $YCXX_LIT_VERSION (default: the LLVM release
#                      the libc++ suite comes from), so no install is needed;
#                      else a lit on PATH.
#                    Returns 1, with a hint, when none is available.

ycxx_env_load() {
  [ -n "${YCXX_GXX:-}${YCXX_CLANGXX:-}" ] && return 0
  ycxx__conf=${YCXX_TOOLCHAINS:-${XDG_DATA_HOME:-$HOME/.local/share}/ycxx/toolchains}/toolchains.env
  [ -f "${ycxx__conf}" ] || return 0
  while IFS='=' read -r ycxx__k ycxx__v; do
    case ${ycxx__k} in
      YCXX_[A-Z_]*)
        if eval "[ -z \"\${${ycxx__k}:-}\" ]"; then
          eval "${ycxx__k}=\${ycxx__v}"
          export "${ycxx__k}"
        fi ;;
    esac
  done <"${ycxx__conf}"
  # macOS: the SDK the compilers were provisioned against (as activate.sh does).
  if [ -z "${SDKROOT:-}" ] && [ -n "${YCXX_SDKROOT:-}" ]; then SDKROOT=$YCXX_SDKROOT; export SDKROOT; fi
  ycxx_env_file=${ycxx__conf}
}

ycxx_lit_cmd() {
  if [ -n "${YCXX_LIT:-}" ]; then
    ycxx_lit=$YCXX_LIT
  elif command -v uvx >/dev/null 2>&1; then
    ycxx_lit="uvx --quiet --from lit==${YCXX_LIT_VERSION:-23.1.5} lit"
  elif command -v lit >/dev/null 2>&1; then
    ycxx_lit=lit
  else
    echo "error: lit not found. Install uv (https://docs.astral.sh/uv/: on macOS 'brew install uv'," >&2
    echo "       elsewhere 'curl -LsSf https://astral.sh/uv/install.sh | sh'); lit then runs through" >&2
    echo "       uvx. Or set YCXX_LIT to a lit command." >&2
    return 1
  fi
}

# ycxx_suite_dirs: where the external suites are. Sets ycxx_libcxx_tests and
# ycxx_libstdcxx_tests: $LIBCXX_TESTS / $LIBSTDCXX_TESTS when set; else /opt/src (this project's
# containers and CI); else the cache that tools/fetch-suites fills ($YCXX_SUITES, default
# ~/.local/share/ycxx/suites).
ycxx_suites_cache() { echo "${YCXX_SUITES:-${XDG_DATA_HOME:-$HOME/.local/share}/ycxx/suites}"; }
ycxx_suite_dirs() {
  ycxx__cache=$(ycxx_suites_cache)
  if [ -n "${LIBCXX_TESTS:-}" ]; then ycxx_libcxx_tests=$LIBCXX_TESTS
  elif [ -d /opt/src/llvm-project/libcxx/test ]; then ycxx_libcxx_tests=/opt/src/llvm-project/libcxx/test
  else ycxx_libcxx_tests=$ycxx__cache/llvm-project/libcxx/test; fi
  if [ -n "${LIBSTDCXX_TESTS:-}" ]; then ycxx_libstdcxx_tests=$LIBSTDCXX_TESTS
  elif [ -d /opt/src/libstdcxx-testsuite ]; then ycxx_libstdcxx_tests=/opt/src/libstdcxx-testsuite
  else ycxx_libstdcxx_tests=$ycxx__cache/libstdcxx-testsuite; fi
}

# ycxx_run_config: the configuration of a suite run, from YCXX_LINKAGE=shared, SANITIZER,
# YCXX_HARDENED=1 and YCXX_CXXFLAGS / YCXX_CONFIG_NAME (the last three: own suite only). Sets
# ycxx_config_name (the name of the extra flags: $YCXX_CONFIG_NAME, else made from the flags,
# "-fno-exceptions -O2" -> "fno-exceptions-O2") and ycxx_run_suffix, what run names, logs and
# baseline files carry after the compiler: [-shared][-<sanitizers>][-hardened][-<config name>].
# Returns 1, with a message, on a name that cannot be part of a file name or an unknown linkage.
ycxx_run_config() {
  ycxx_config_name=${YCXX_CONFIG_NAME:-}
  if [ -z "${ycxx_config_name}" ] && [ -n "${YCXX_CXXFLAGS:-}" ]; then
    ycxx_config_name=$(printf '%s' "$YCXX_CXXFLAGS" | tr -c 'A-Za-z0-9=._' '-' | tr -s '-' | sed 's/^-//; s/-$//')
  fi
  case ${ycxx_config_name} in
    *[!A-Za-z0-9=._-]*|-*)
      echo "error: configuration name '${ycxx_config_name}': use letters, digits, '.', '_', '=' and '-'" >&2
      return 1 ;;
  esac
  case ${YCXX_LINKAGE:-static} in
    static|shared) ;;
    *) echo "error: YCXX_LINKAGE='${YCXX_LINKAGE}': static or shared" >&2; return 1 ;;
  esac
  ycxx_run_suffix=
  [ "${YCXX_LINKAGE:-static}" = shared ] && ycxx_run_suffix=-shared
  ycxx_run_suffix=${ycxx_run_suffix}${SANITIZER:+-$(echo "$SANITIZER" | tr , -)}
  [ "${YCXX_HARDENED:-0}" = 1 ] && ycxx_run_suffix=${ycxx_run_suffix}-hardened
  ycxx_run_suffix=${ycxx_run_suffix}${ycxx_config_name:+-${ycxx_config_name}}
  return 0
}

# ycxx_is_wasm_target NAME: returns 0 for supported WebAssembly target triples.
ycxx_is_wasm_target() {
  case ${1:-} in
    wasm32-wasip1|wasm64-wasip1) return 0 ;;
    *) return 1 ;;
  esac
}

# ycxx_wasmtime_cmd: locates the wasmtime runner ($YCXX_WASMTIME, else wasmtime on PATH) and sets
# ycxx_wasmtime. Returns 1 with an error message when not found.
ycxx_wasmtime_cmd() {
  if [ -n "${YCXX_WASMTIME:-}" ]; then
    case ${YCXX_WASMTIME} in
      */*)
        if [ -f "${YCXX_WASMTIME}" ] && [ -x "${YCXX_WASMTIME}" ]; then
          ycxx_wasmtime=$YCXX_WASMTIME
          return 0
        fi ;;
      *)
        ycxx__wt=$(command -v "${YCXX_WASMTIME}" 2>/dev/null || true)
        case ${ycxx__wt} in
          /*)
            if [ -f "${ycxx__wt}" ] && [ -x "${ycxx__wt}" ]; then
              ycxx_wasmtime=$YCXX_WASMTIME
              return 0
            fi ;;
        esac ;;
    esac
    echo "error: YCXX_WASMTIME='${YCXX_WASMTIME}' not found or not executable" >&2
    return 1
  fi
  ycxx__wt=$(command -v wasmtime 2>/dev/null || true)
  case ${ycxx__wt} in
    /*)
      if [ -f "${ycxx__wt}" ] && [ -x "${ycxx__wt}" ]; then
        ycxx_wasmtime=wasmtime
        return 0
      fi ;;
  esac
  echo "error: wasmtime not found on PATH (required to run WebAssembly conformance tests; install wasmtime or set YCXX_WASMTIME)" >&2
  return 1
}

# ycxx_wasi_sdk_discover TARGET REPO: resolves WASI sysroot (ycxx_wasi_sysroot) and optional
# compiler-rt builtins archive (ycxx_wasi_builtins) without hardcoded machine-local paths.
ycxx_wasi_sdk_discover() {
  ycxx__target=$1
  ycxx__repo=$2
  ycxx_wasi_sysroot=
  ycxx_wasi_builtins=

  if [ -n "${YCXX_WASI_SYSROOT:-}" ]; then
    if [ ! -d "${YCXX_WASI_SYSROOT}" ]; then
      echo "error: YCXX_WASI_SYSROOT='${YCXX_WASI_SYSROOT}' is not a directory" >&2
      return 1
    fi
    ycxx_wasi_sysroot=$YCXX_WASI_SYSROOT
  elif [ -n "${WASI_SYSROOT:-}" ]; then
    if [ ! -d "${WASI_SYSROOT}" ]; then
      echo "error: WASI_SYSROOT='${WASI_SYSROOT}' is not a directory" >&2
      return 1
    fi
    ycxx_wasi_sysroot=$WASI_SYSROOT
  elif [ -n "${WASI_SDK_PATH:-}" ] && [ -d "${WASI_SDK_PATH}/share/wasi-sysroot" ]; then
    ycxx_wasi_sysroot=${WASI_SDK_PATH}/share/wasi-sysroot
  else
    ycxx__xdg_cache=${XDG_CACHE_HOME:-${HOME:-}/.cache}
    ycxx__tc=${YCXX_TOOLCHAINS:-${XDG_DATA_HOME:-${HOME:-}/.local/share}/ycxx/toolchains}
    for ycxx__cand in "${ycxx__repo}/../.cache/wasi-sdk"/wasi-sysroot*; do
      if [ -d "${ycxx__cand}" ]; then ycxx_wasi_sysroot=${ycxx__cand}; fi
    done
    if [ -z "${ycxx_wasi_sysroot}" ]; then
      for ycxx__cand in "${ycxx__xdg_cache}/wasi-sdk"/wasi-sysroot*; do
        if [ -d "${ycxx__cand}" ]; then ycxx_wasi_sysroot=${ycxx__cand}; fi
      done
    fi
    if [ -z "${ycxx_wasi_sysroot}" ]; then
      for ycxx__cand in "${ycxx__tc}"/wasi-sysroot*; do
        if [ -d "${ycxx__cand}" ]; then ycxx_wasi_sysroot=${ycxx__cand}; fi
      done
    fi
    if [ -z "${ycxx_wasi_sysroot}" ] && [ -d /opt/wasi-sdk/share/wasi-sysroot ]; then
      ycxx_wasi_sysroot=/opt/wasi-sdk/share/wasi-sysroot
    fi
    if [ -z "${ycxx_wasi_sysroot}" ]; then
      for ycxx__cand in /opt/wasi-sysroot*; do
        if [ -d "${ycxx__cand}" ]; then ycxx_wasi_sysroot=${ycxx__cand}; fi
      done
    fi
    if [ -z "${ycxx_wasi_sysroot}" ] && [ -d /usr/share/wasi-sysroot ]; then
      ycxx_wasi_sysroot=/usr/share/wasi-sysroot
    fi
  fi
  if [ -z "${ycxx_wasi_sysroot}" ]; then
    echo "error: WASI sysroot not found for ${ycxx__target}; set YCXX_WASI_SYSROOT (or WASI_SYSROOT) or configure build/${ycxx__target} manually" >&2
    return 1
  fi

  case ${ycxx__target} in
    wasm64-*) ycxx__arch=wasm64 ycxx__triple=wasm64-unknown-wasip1 ycxx__alt=wasm64-unknown-wasi ;;
    *)        ycxx__arch=wasm32 ycxx__triple=wasm32-unknown-wasip1 ycxx__alt=wasm32-unknown-wasi ;;
  esac

  if [ -n "${YCXX_WASI_BUILTINS:-}" ]; then
    if [ ! -f "${YCXX_WASI_BUILTINS}" ]; then
      echo "error: YCXX_WASI_BUILTINS='${YCXX_WASI_BUILTINS}' is not a regular file" >&2
      return 1
    fi
    ycxx_wasi_builtins=$YCXX_WASI_BUILTINS
    return 0
  fi

  ycxx__cxx=${YCXX_CLANGXX:-clang++-23}
  for ycxx__rtname in "libclang_rt.builtins-${ycxx__arch}.a" "libclang_rt.builtins.a"; do
    ycxx__rt=$("${ycxx__cxx}" --target="${ycxx__target}" -print-file-name="${ycxx__rtname}" 2>/dev/null || true)
    case ${ycxx__rt} in
      /*) if [ -f "${ycxx__rt}" ]; then ycxx_wasi_builtins=; return 0; fi ;;
    esac
  done

  ycxx__sysroot_parent=$(dirname "${ycxx_wasi_sysroot}")
  ycxx__xdg_cache=${XDG_CACHE_HOME:-${HOME:-}/.cache}
  if [ -n "${WASI_SDK_PATH:-}" ]; then
    for ycxx__t in "${ycxx__triple}" "${ycxx__alt}"; do
      for ycxx__cand in "${WASI_SDK_PATH}/lib/clang"/*/lib/"${ycxx__t}"/libclang_rt.builtins*.a; do
        if [ -f "${ycxx__cand}" ]; then ycxx_wasi_builtins=${ycxx__cand}; fi
      done
      if [ -n "${ycxx_wasi_builtins}" ]; then break; fi
    done
  fi
  if [ -z "${ycxx_wasi_builtins}" ]; then
    for ycxx__t in "${ycxx__triple}" "${ycxx__alt}"; do
      for ycxx__cand in "${ycxx__sysroot_parent}"/libclang_rt*/"${ycxx__t}"/libclang_rt.builtins*.a; do
        if [ -f "${ycxx__cand}" ]; then ycxx_wasi_builtins=${ycxx__cand}; fi
      done
      if [ -n "${ycxx_wasi_builtins}" ]; then break; fi
    done
  fi
  if [ -z "${ycxx_wasi_builtins}" ]; then
    for ycxx__t in "${ycxx__triple}" "${ycxx__alt}"; do
      for ycxx__cand in "${ycxx__repo}/../.cache/wasi-sdk"/libclang_rt*/"${ycxx__t}"/libclang_rt.builtins*.a; do
        if [ -f "${ycxx__cand}" ]; then ycxx_wasi_builtins=${ycxx__cand}; fi
      done
      if [ -n "${ycxx_wasi_builtins}" ]; then break; fi
    done
  fi
  if [ -z "${ycxx_wasi_builtins}" ]; then
    for ycxx__t in "${ycxx__triple}" "${ycxx__alt}"; do
      for ycxx__cand in "${ycxx__xdg_cache}/wasi-sdk"/libclang_rt*/"${ycxx__t}"/libclang_rt.builtins*.a; do
        if [ -f "${ycxx__cand}" ]; then ycxx_wasi_builtins=${ycxx__cand}; fi
      done
      if [ -n "${ycxx_wasi_builtins}" ]; then break; fi
    done
  fi

  if [ -z "${ycxx_wasi_builtins}" ]; then
    echo "error: WASI compiler-rt builtins not found for ${ycxx__target} (and ${ycxx__cxx} does not ship them); set YCXX_WASI_BUILTINS to libclang_rt.builtins.a or configure build/${ycxx__target} manually" >&2
    return 1
  fi
  return 0
}
