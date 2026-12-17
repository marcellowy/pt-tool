#!/bin/sh

DATE=$(date +"%Y%m%d%H%M%S")

if [ -f /app/pt-tool/pt-tool ]; then
    mv /app/pt-tool/pt-tool "/app/pt-tool/pt-tool.$DATE"
    echo "已备份旧版本 -> /app/pt-tool/pt-tool.$DATE"
else
    echo "跳过备份：/app/pt-tool/pt-tool 不存在"
fi

if [ -f pt-tool ]; then
    cp -a pt-tool /app/pt-tool/pt-tool
    supervisorctl restart pt-tool
    if [ $? -eq 0 ]; then
        echo "部署完成并已重启 pt-tool"
    else
        echo "部署失败，退出码: $?" >&2
        exit 1
    fi
    
else
    echo "中止部署：build/pt-tool 不存在" >&2
    exit 1
fi
