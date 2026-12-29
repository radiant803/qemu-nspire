# source this to get the ndless toolchain on PATH (bash or zsh)
QN_ROOT="${QN_ROOT:-$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" && pwd)}"
export QN_ROOT
export USERPROFILE="$QN_ROOT/.sdk/home"
export PATH="$QN_ROOT/.sdk/bin:$QN_ROOT/.sdk/lib/ndless-sdk/bin:$QN_ROOT/.sdk/lib/ndless-sdk/toolchain/install/bin:$PATH"
