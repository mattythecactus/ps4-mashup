#!/bin/sh
P=~/BotWork/Developer/ps4; cd "$(dirname "$0")"
export PATH=$P/toolchains/clang+llvm-18.1.8-x86_64-linux-gnu-ubuntu-18.04/bin:$PATH
export LD_LIBRARY_PATH=$P/toolchains/shim
export OO_PS4_TOOLCHAIN=$P/toolchains/OpenOrbis/PS4Toolchain
make eboot.bin
CLR_OPENSSL_VERSION_OVERRIDE=1.0.0 LD_LIBRARY_PATH=/home/chris/.steam/debian-installation/ubuntu12_32/steam-runtime/lib/x86_64-linux-gnu OPENSSL_CONF=/dev/null DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1 make