#!/bin/bash
# Build raylib Games Collection APK (C / raylib / NativeActivity, no Java code)
set -e
ROOT=$(cd "$(dirname "$0")" && pwd)
SDK=${SDK:-/opt/sdk}
NDK=$SDK/android-ndk-r27c
BT=/usr/bin                      # aapt2 / zipalign / apksigner (arm64 host)
PLAT=$SDK/android-34/android.jar
RAYLIB=${RAYLIB:-/tmp/raylib/src}
GAMES_SRC=${GAMES_SRC:-$ROOT/games}
API=24
B=$ROOT/build
SYSROOT=$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot
RESDIR=$NDK/toolchains/llvm/prebuilt/linux-x86_64/lib/clang/18
GLUE=$NDK/sources/android/native_app_glue
ABIS=${ABIS:-"arm64-v8a armeabi-v7a"}

GAMES="drturtle just_do skully_escape koala_seasons wave_collector cat_vs_roomba retro_maze_3d"

rm -rf $B; mkdir -p $B/games $B/assets/thumbs $B/apk/lib

# ---- 1. Game sources + assets (resource paths namespaced per game) ----
for g in $GAMES; do
  mkdir -p $B/games/$g $B/assets/$g
  if [ $g = drturtle ]; then cp $GAMES_SRC/drturtle/src/06_drturtle_final.c $B/games/$g/
  else cp $GAMES_SRC/$g/src/*.c $GAMES_SRC/$g/src/*.h $B/games/$g/ 2>/dev/null || cp $GAMES_SRC/$g/src/*.c $B/games/$g/; fi
  sed -i "s#\"resources/#\"$g/resources/#g" $B/games/$g/*.c
  cp -r $GAMES_SRC/$g/src/resources $B/assets/$g/
done
# drop unused heavy/irrelevant files
find $B/assets -name "*.psd" -o -name "*.xcf" -o -name "*.ase" -o -name "*.aseprite" | xargs -r rm -f
cp $ROOT/thumbs/*.png $B/assets/thumbs/
mkdir -p $B/assets/fonts && cp $ROOT/fa/font/Vazirmatn-Bold.ttf $B/assets/fonts/
# Persian localisation (shapes text, patches game literals, generates fa_ui.h)
python3 $ROOT/fa/gen.py $B/games $B/fa_ui.h

# ---- 2. Native build per ABI ----
for ABI in $ABIS; do
  case $ABI in
    arm64-v8a)   CC="clang --target=aarch64-linux-android$API --sysroot=$SYSROOT"; ARCHF="" ;;
    armeabi-v7a) CC="clang --target=armv7a-linux-androideabi$API --sysroot=$SYSROOT"; ARCHF="-march=armv7-a -mfloat-abi=softfp -mfpu=vfpv3-d16" ;;
  esac
  LF="-fuse-ld=lld -rtlib=compiler-rt -unwindlib=none -resource-dir=$RESDIR"
  O=$B/obj/$ABI; L=$B/apk/lib/$ABI; mkdir -p $O $L
  CF="-O2 -fPIC -DPLATFORM_ANDROID -D__ANDROID__ -DGRAPHICS_API_OPENGL_ES2 $ARCHF -Wno-everything"
  echo "[$ABI] raylib"
  for m in rcore rshapes rtextures rtext rmodels raudio utils; do
    $CC $CF -I$RAYLIB -I$GLUE -c $RAYLIB/$m.c -o $O/$m.o &
  done
  $CC $CF -I$GLUE -c $GLUE/android_native_app_glue.c -o $O/glue.o &
  $CC $CF -I$RAYLIB -I$B -c $ROOT/src/host.c -o $O/host.o &
  wait
  $CC $LF -shared -o $L/libmain.so $O/*.o -u ANativeActivity_onCreate \
      -landroid -llog -lEGL -lGLESv2 -lOpenSLES -lm -ldl -Wl,--no-undefined -Wl,-z,max-page-size=16384
  for g in $GAMES; do
    echo "[$ABI] $g"
    GF="$CF -UPLATFORM_ANDROID"
    [ $g = koala_seasons ] && GF="$CF"
    mkdir -p $O/$g
    for f in $B/games/$g/*.c; do
      $CC $GF -I$RAYLIB -I$B/games/$g -include $ROOT/src/shim.h -c $f -o $O/$g/$(basename $f .c).o &
    done; wait
    $CC $LF -shared -o $L/libgame_$g.so $O/$g/*.o -L$L -lmain -lm -Wl,-z,max-page-size=16384
  done
  llvm-strip-19 --strip-unneeded $L/*.so
done

# ---- 3. Package ----
mkdir -p $B/res/mipmap-xxxhdpi
cp $ROOT/icon.png $B/res/mipmap-xxxhdpi/ic_launcher.png
$BT/aapt2 compile --dir $B/res -o $B/res.zip
$BT/aapt2 link -o $B/unsigned.apk -I $PLAT --manifest $ROOT/AndroidManifest.xml \
   -A $B/assets $B/res.zip --min-sdk-version $API --target-sdk-version 34 \
   --version-code 1 --version-name 1.0 -0 png -0 ogg -0 wav -0 mp3
(cd $B/apk && zip -qr -0 $B/unsigned.apk lib)
$BT/zipalign -f -p 16 $B/unsigned.apk $B/aligned.apk
[ -f $ROOT/release.keystore ] || keytool -genkeypair -keystore $ROOT/release.keystore -alias raylib \
   -keyalg RSA -keysize 2048 -validity 10000 -storepass raylib123 -keypass raylib123 \
   -dname "CN=raylib games collection" >/dev/null 2>&1
$BT/apksigner sign --ks $ROOT/release.keystore --ks-pass pass:raylib123 --key-pass pass:raylib123 \
   --out $ROOT/raylib_games_collection.apk $B/aligned.apk
$BT/apksigner verify $ROOT/raylib_games_collection.apk && ls -la $ROOT/raylib_games_collection.apk
