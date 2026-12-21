#!/bin/sh

# 需要在发布的机器上安装好本机的ssh-key验证,避免输入密码
# 并在本机添加如下环境变量
#export VCPKG_ROOT="/usr/local/app/vcpkg"
#export REMOTE_PORT=""
#export REMOTE_USER=""
#export REMOTE_HOST=""

REMOTE_PORT="${REMOTE_PORT:-22}"
SRC_FILE="build/Release/pt-tool"
REMOTE_TMP_DIR="/tmp"

if [ -z "$REMOTE_USER" ] || [ -z "$REMOTE_HOST" ]; then
    echo "REMOTE_USER and REMOTE_HOST must be set" >&2
    exit 1
fi

if [ ! -f "$SRC_FILE" ]; then
    echo "$SRC_FILE must be exists" >&2
    exit 1
fi

do_scp() {
    local src="$1"
    local dest="$2"
    
    if [ -z "$src" ] || [ -z "$dest" ]; then
        echo "do_scp: 用法 do_scp <本地文件> <远端路径>" >&2
        return 2
    fi
    
    if [ ! -f "$src" ]; then
        echo "do_scp: 本地文件不存在: $src" >&2
        return 1
    fi
    
    local rc=0
    scp -P "$REMOTE_PORT" "$src" "$REMOTE_USER@$REMOTE_HOST:$dest" || rc=$?
    if [ $rc -ne 0 ]; then
        echo "do_scp: 上传失败 (rc=$rc): $src -> $REMOTE_HOST:$dest" >&2
    fi
    return $rc
}

do_ssh() {
    local cmd="$1"
    
    if [ -z "$cmd" ]; then
        echo "do_ssh: 用法 do_ssh <远程命令>" >&2
        return 2
    fi
    
    local rc=0
    ssh -p $REMOTE_PORT $REMOTE_USER@$REMOTE_HOST "$cmd" || rc=$?
    if [ $rc -ne 0 ]; then
        echo "do_ssh: 远程命令失败 (rc=$rc): $cmd" >&2
    fi
    return $rc
}

if ! do_scp "$SRC_FILE" $REMOTE_TMP_DIR; then
    echo "上传失败，中止" >&2
    exit 1
fi

if ! do_scp "publish.sh" $REMOTE_TMP_DIR; then
    echo "上传失败，中止" >&2
    exit 1
fi

if ! do_ssh "cd /tmp && sh publish.sh"; then
    echo "ssh 执行失败" >&2
    exit 1
fi
