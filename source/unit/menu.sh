#!/bin/ksh
# AANAV: called by the green menu (and by the boot protection) with one command; the answer goes to the screen.
{
    PATH=/proc/boot:/bin:/usr/bin:/sbin:/usr/sbin:/extbin/apps/bin:/extbin/apps/usr/bin:/ffs/sbin:$PATH
    export PATH
    mount -uw /extbin >/dev/null 2>&1
    mount -uw /extbin/apps >/dev/null 2>&1
    case "$1" in
    savelog|restore1|restore2)
        mount -uw /sdc1 >/dev/null 2>&1
        mount -uw /sdc0 >/dev/null 2>&1 ;;
    esac
    /extbin/apps/aanav/aanav-tool menu "$@" 2>&1
    case "$1" in
    status|check|unit|savelog|restore1) ;;
    *) MountPathSync /extbin/apps >/dev/null 2>&1 ;;
    esac
    exit 0
}
