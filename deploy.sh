#!/bin/sh

REMOTE_PORT="${REMOTE_PORT:-22}"

if [ -z "$REMOTE_USER" ] || [ -z "$REMOTE_HOST" ]; then
    echo "REMOTE_USER 和 REMOTE_HOST must be set" >&2
    exit 1
fi

if [ -f build/pt-tool ]; then
    SRC="build/pt-tool"
    DEST="/root/"
    scp -P "$REMOTE_PORT" "$SRC" "$REMOTE_USER@$REMOTE_HOST:$DEST"
    if [ $? -eq 0 ]; then
        echo "scp 成功"
    else
        echo "scp 失败，退出码: $?" >&2
        exit 1
    fi
    
    SRC="publish.sh"
    DEST="/root/"
    scp -P "$REMOTE_PORT" "$SRC" "$REMOTE_USER@$REMOTE_HOST:$DEST"
    if [ $? -eq 0 ]; then
        echo "scp 成功"
    else
        echo "scp 失败，退出码: $?" >&2
        exit 1
    fi
    
    ssh -p $REMOTE_PORT $REMOTE_USER@$REMOTE_HOST "cd /root/ && sh publish.sh"
    if [ $? -eq 0 ]; then
        echo "ssh 成功"
    else
        echo "ssh 失败，退出码: $?" >&2
        exit 1
    fi
else
    echo "中止部署：build/pt-tool 不存在" >&2
    exit 1
fi
