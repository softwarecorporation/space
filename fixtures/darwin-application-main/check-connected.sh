#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: check-connected.sh SDK Spectacle.nib kernel.bin providers-dir out [Assets.car]}")
nib=$(realpath "${2:?}"); kernel=$(realpath "${3:?}"); p=$(realpath "${4:?}"); out=$(realpath -m "${5:?}")
here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
mkdir -p "$out"; export TMPDIR="$out"
python3 "$here/connected-nib.py" "$nib" header > "$out/expected.h"
clang-19 -std=c11 -Os -Wall -Wextra -Werror -DSPACE_NIB_STARTUP_PLAN -I"$root/services" \
    -fPIC -shared "$root/services/darwin-nib-reader.c" -o "$out/reader.so"
python3 "$here/../darwin-nib-plan/check-reader.py" "$out/reader.so" "$nib" "$out"
for client in capture stock direct-menu-client denied-menu-client wrong-menu-client \
              workspace-commands-client \
              scroll-outlets-client missing-outline-delegate-client missing-outline-data-source-client \
              lock-client disclosure-client window-client responder-client bad-search-client nil-target-client menu-text-client popup-client volume-client popup-delegate-client popup-binding-client outlet-client progress-client defaults-client binding-client scroll-client column-client scroll-menu-client tree-client bound-tree-client bad-tree-client; do
    flags=(); frameworks=()
    case $client in
        stock) flags=(-DPROVIDER_LINKS);;
        direct-menu-client) flags=(-DDIRECT_MENU);;
        denied-menu-client) flags=(-DDIRECT_MENU -DDENY_DIRECT_MENU);;
        wrong-menu-client) flags=(-DDIRECT_MENU -DWRONG_MENU_TYPE);;
        lock-client) flags=(-DLOCK_IMAGE);;
        window-client) flags=(-DWINDOW_DELEGATE);;
        responder-client) flags=(-DINITIAL_FIRST_RESPONDER); frameworks=(-framework CoreFoundation);;
        bad-search-client) flags=(-DINITIAL_FIRST_RESPONDER -DBAD_SEARCH_ABI);;
        scroll-client) flags=(-DSCROLL);;
        column-client) flags=(-DSCROLL -DCOLUMN);;
        scroll-menu-client) flags=(-DSCROLL -DCOLUMN -DSCROLL_MENU);;
        scroll-outlets-client|missing-outline-delegate-client|missing-outline-data-source-client)
            flags=(-DSCROLL -DSCROLL_MENU)
            if [[ $client != missing-outline-delegate-client ]]; then flags+=(-DOUTLINE_DELEGATE); fi
            if [[ $client != missing-outline-data-source-client ]]; then flags+=(-DOUTLINE_DATA_SOURCE); fi;;
        tree-client) flags=(-DTREE_BINDING -fblocks);;
        bound-tree-client) flags=(-DTREE_BINDING -DSCROLL -fblocks);;
        bad-tree-client) flags=(-DTREE_BINDING -DBAD_TREE_ABI -fblocks);;
        nil-target-client) flags=(-DNIL_TARGET);;
        workspace-commands-client) flags=(-DWORKSPACE_COMMANDS);;
        menu-text-client) flags=(-DMENU_TEXT);;
        popup-client) flags=(-DPOPUPS -fblocks);;
        volume-client) flags=(-DPOPUPS -DVOLUME_POPUP);;
        popup-delegate-client) flags=(-DPOPUPS -DVOLUME_POPUP -DPOPUP_DELEGATE);;
        outlet-client) flags=(-DPOPUPS -DMENU_OUTLET);;
        progress-client) flags=(-DPROGRESS);;
        defaults-client|binding-client|disclosure-client|popup-binding-client)
            flags=(-DDEFAULTS); frameworks=(-framework CoreFoundation)
            if [[ $client == popup-binding-client ]]; then flags+=(-DPOPUPS); fi
            if [[ $client == disclosure-client ]]; then flags+=(-DDISCLOSURE); fi
            if [[ $client == binding-client ]]; then flags+=(-DBINDING); fi;;
    esac
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror -fobjc-arc -fno-stack-protector \
        -I"$out" "${flags[@]}" -c "$here/connected.m" -o "$out/$client.o"
    ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" "$out/$client.o" \
        -framework AppKit -framework Foundation "${frameworks[@]}" -lobjc -lSystem -o "$out/$client"
done
methods=$(llvm-objdump-19 --macho --section=__TEXT,__objc_methname "$out/nil-target-client")
if [[ $methods != *showPreferencesWindow:* || $methods == *arrangeInFront:* ]]; then
    echo 'expected compiled Preferences but archive-only arrangeInFront: in nil-target client' >&2; exit 1
fi
if grep -aEq 'hideOtherApplications:|unhideAllApplications:' "$out/workspace-commands-client"; then
    echo 'expected archive-only workspace selectors' >&2; exit 1
fi
if grep -aEq 'submenuAction:|orderFrontStandardAboutPanel:' "$out/stock"; then echo 'stock client references provider selector' >&2; exit 1; fi
if grep -aq 'setMenu:' "$out/outlet-client"; then echo 'outlet client references menu setter' >&2; exit 1; fi
if grep -aq 'setStatusItemMenu:' "$out"/{direct,denied,wrong}-menu-client; then echo 'direct ivar client references status menu setter' >&2; exit 1; fi
for mode in window-delegate wrong-window-delegate duplicate-window-delegate \
            direct-menu denied-menu wrong-menu \
            initial-first-responder startup popup-startup wrong-initial-first-responder cell-initial-first-responder duplicate-initial-first-responder \
            wrong-search-delegate duplicate-search-delegate bad-abi-search-delegate \
            wrong-search-menu-template submenu-search-menu-template duplicate-search-menu-template \
            connected remapped provider-links bad-action wrong-type missing-class missing-method unknown-action popups popup-outlet swapped-popup scroll column tree bound-tree \
            scroll-menu wrong-header-menu wrong-outline-menu \
            scroll-outlets missing-outline-delegate missing-outline-data-source \
            volume-popup popup-delegate tree-binding outline-binding bad-abi-tree-binding \
            popup-binding popup-binding-view popup-binding-label duplicate-popup-binding \
            bad-progress bad-help duplicate-help duplicate-button-help cell-button-help progress defaults bad-defaults duplicate-defaults \
            workspace-commands wrong-workspace-commands \
            nil-target app-destination null-destination integer-destination visible disclosure bad-disclosure cell-disclosure setter-disclosure \
            lock bad-lock bad-lock-state bad-picker \
            menu-text menu-text-surrogate menu-text-overlong menu-text-control menu-text-key-control menu-text-backspace \
            binding duplicate-binding binding-path binding-label binding-target binding-push \
            duplicate-menu-binding separator-binding binding-mask binding-options binding-options-true \
            binding-options-zero binding-options-key binding-options-duplicate; do
    if [[ ( $mode == startup || $mode == popup-startup ) && -z ${6:-} ]]; then continue; fi
    run="$out/$mode"; app="$run/LaunchProbe.app/Contents"; mkdir -p "$app/MacOS" "$app/Resources"
    startup="$app/Resources/Startup.nib"
    case $mode in
        direct-menu|denied-menu|wrong-menu) client="$mode-client"; cp "$nib" "$startup";;
        popups|popup-startup) client=popup-client; python3 "$here/connected-nib.py" "$nib" "$mode" "$out/StandardPopups.nib" > "$startup";;
        *popup-binding*) client=popup-binding-client; python3 "$here/connected-nib.py" "$nib" "$mode" "$out/StandardPopups.nib" > "$startup";;
        popup-outlet) client=outlet-client; cp "$out/PopupOutlet.nib" "$startup";;
        swapped-popup) client=popup-client; cp "$out/Popups.nib" "$startup";;
        volume-popup) client=volume-client; cp "$out/Popups.nib" "$startup";;
        popup-delegate) client=popup-delegate-client; cp "$out/PopupDelegate.nib" "$startup";;
        scroll) client=scroll-client; cp "$out/Scroll.nib" "$startup";;
        column) client=column-client; cp "$out/Column.nib" "$startup";;
        scroll-menu|wrong-header-menu|wrong-outline-menu)
            client=scroll-menu-client; python3 "$here/connected-nib.py" "$nib" "$mode" "$out/Column.nib" > "$startup";;
        scroll-outlets|missing-outline-delegate|missing-outline-data-source)
            client="$mode-client"; cp "$out/ScrollOutlets.nib" "$startup";;
        tree) client=capture; cp "$out/Tree.nib" "$startup";;
        bound-tree) client=capture; cp "$out/BoundTree.nib" "$startup";;
        outline-binding) client=bound-tree-client; cp "$out/BoundTree.nib" "$startup";;
        tree-binding) client=tree-client; cp "$out/TreeModel.nib" "$startup";;
        bad-abi-tree-binding) client=bad-tree-client; cp "$out/TreeModel.nib" "$startup";;
        visible) client=capture; cp "$out/Visible.nib" "$startup";;
        startup|*initial-first-responder|*search-delegate|*search-menu-template)
            client=responder-client
            if [[ $mode == bad-abi-search-delegate ]]; then client=bad-search-client; fi
            python3 "$here/connected-nib.py" "$nib" "$mode" "$out/Search.nib" > "$startup";;
        *binding*) client=binding-client; python3 "$here/connected-nib.py" "$nib" "$mode" "$out/Switches.nib" > "$startup";;
        *) client=capture; if [[ $mode == provider-links ]]; then client=stock; fi
           if [[ $mode == *lock* || $mode == bad-picker ]]; then client=lock-client; fi
           if [[ $mode == *disclosure ]]; then client=disclosure-client; fi
           if [[ $mode == *window-delegate ]]; then client=window-client; fi
           if [[ $mode == nil-target || $mode == *-destination ]]; then client=nil-target-client; fi
           if [[ $mode == *workspace-commands ]]; then client=workspace-commands-client; fi
           if [[ $mode == menu-text* ]]; then client=menu-text-client; fi
           if [[ $mode == progress || $mode == bad-progress || $mode == *-help ]]; then client=progress-client; fi
           if [[ $mode == *defaults ]]; then client=defaults-client; fi
           python3 "$here/connected-nib.py" "$nib" "$mode" > "$startup";;
    esac
    cp "$here/Info.plist" "$app/Info.plist"; cp "$out/$client" "$app/MacOS/LaunchProbe"
    images=("20:$run/LaunchProbe.app" "21:$p/libsystem.bin" "23:$p/foundation.bin" "24:$p/libobjc.bin" "27:$p/appkit.bin" "29:$p/corefoundation.bin")
    if [[ $mode != startup && $mode != popup-startup ]]; then
        python3 "$root/scripts/pack-sci-image.py" "$kernel" "$run/guest.bin" "${images[@]}"
        python3 "$here/check-connected.py" "$run" "$mode"
    fi
    if [[ ( $mode == lock || $mode == disclosure || $mode == initial-first-responder || $mode == startup || $mode == popup-startup ) && -n ${6:-} ]]; then
        cp "$6" "$app/Resources/Assets.car"
        python3 "$root/scripts/pack-sci-image.py" --bundle-resource Assets.car "$kernel" "$run/modal.bin" "${images[@]}" "38:$p/zlib.bin"
        python3 "$here/../darwin-dialog/check-modal.py" "$run/modal.bin" "$run/modal" "$mode"
    fi
    if [[ $mode == provider-links ]]; then
        for action in about submenu; do python3 "$here/check-connected.py" "$run" "$action"; done
    fi
done
