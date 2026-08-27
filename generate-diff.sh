#!/bin/bash

# 确保在当前目录（current）下执行
cd "$(dirname "$0")" || exit 1

# 遍历所有子目录
for dir in */; do
    dir="${dir%/}"  # 去除末尾的斜杠
    
    # 跳过非目录条目
    [ -d "$dir" ] || continue
    
    # 检查是否为Git仓库
    if [ -d "$dir/.git" ]; then
        (
            # 进入子目录
            cd "$dir" || { echo "无法进入目录: $dir"; exit 1; }
            # 添加所有修改（包括新文件和删除的文件）
            git add . --all
            # 检查是否有未提交的修改
            if ! git diff HEAD --quiet; then
                # 生成diff文件到当前目录
                git diff HEAD > "../${dir}.diff"
                echo "已生成: ${dir}.diff"
            fi
        )
    fi
done
