#!/usr/bin/env python3
"""
Script để sinh đề bài Procon 2025 theo từng kích thước.

Quy tắc:
- Kích thước n: 4 ≤ n ≤ 24 và n là số chẵn
- Mỗi ô chứa số tự nhiên trong đoạn [0, n*n/2 - 1]
- Mỗi số xuất hiện đúng 2 lần trong toàn bộ bảng
"""

import json
import random
import time
from pathlib import Path
from typing import List


def generate_board(n: int) -> List[List[int]]:
    """
    Sinh bảng số vuông n×n theo quy tắc Procon 2025.
    
    Args:
        n: Kích thước bảng (phải là số chẵn, 4 ≤ n ≤ 24)
    
    Returns:
        Ma trận n×n với mỗi số từ 0 đến n*n/2-1 xuất hiện đúng 2 lần
    """
    if n % 2 != 0 or n < 4 or n > 24:
        raise ValueError(f"Kích thước n={n} không hợp lệ. n phải là số chẵn và 4 ≤ n ≤ 24")
    
    # Tạo danh sách các số, mỗi số xuất hiện 2 lần
    max_value = n * n // 2 - 1
    numbers = []
    for i in range(max_value + 1):
        numbers.extend([i, i])  # Mỗi số xuất hiện đúng 2 lần
    
    # Xáo trộn danh sách
    random.shuffle(numbers)
    
    # Chuyển thành ma trận n×n
    board = []
    idx = 0
    for i in range(n):
        row = []
        for j in range(n):
            row.append(numbers[idx])
            idx += 1
        board.append(row)
    
    return board


def count_pairs(board: List[List[int]]) -> int:
    """
    Đếm số lượng cặp đôi trong bảng.
    Cặp đôi: hai ô kề nhau (chung cạnh) chứa cùng một giá trị.
    
    Args:
        board: Ma trận n×n
    
    Returns:
        Số lượng cặp đôi
    """
    n = len(board)
    pairs = 0
    
    # Kiểm tra theo chiều ngang
    for i in range(n):
        for j in range(n - 1):
            if board[i][j] == board[i][j + 1]:
                pairs += 1
    
    # Kiểm tra theo chiều dọc
    for i in range(n - 1):
        for j in range(n):
            if board[i][j] == board[i + 1][j]:
                pairs += 1
    
    return pairs


def generate_board_with_pairs(n: int, target_pairs: int) -> List[List[int]]:
    """
    Sinh bảng n×n có sẵn số lượng cặp đôi chỉ định.
    
    Cách hoạt động: tạo bảng ngẫu nhiên, sau đó swap giá trị
    để tạo cặp kề nhau cho đến khi đạt target.
    """
    if n % 2 != 0 or n < 4 or n > 24:
        raise ValueError(f"n={n} không hợp lệ")
    
    max_possible = n * n // 2 - 1
    target_pairs = min(target_pairs, max_possible)
    
    best_board = None
    best_pairs = -1
    
    # Thử nhiều lần để tìm bảng gần target nhất
    for attempt in range(200):
        board = generate_board(n)
        
        # Tìm vị trí của từng giá trị
        pos = {}  # value -> [(r, c), (r, c)]
        for r in range(n):
            for c in range(n):
                v = board[r][c]
                if v not in pos:
                    pos[v] = []
                pos[v].append((r, c))
        
        current_pairs = count_pairs(board)
        
        # Thêm cặp bằng cách swap: đưa 2 ô cùng giá trị kề nhau
        values = list(pos.keys())
        random.shuffle(values)
        
        for v in values:
            if current_pairs >= target_pairs:
                break
            
            (r1, c1), (r2, c2) = pos[v]
            
            # Nếu đã kề nhau, skip
            if abs(r1 - r2) + abs(c1 - c2) == 1:
                continue
            
            # Thử đặt ô thứ 2 kề ô thứ 1 (ngang hoặc dọc)
            neighbors = []
            if c1 + 1 < n: neighbors.append((r1, c1 + 1))
            if c1 - 1 >= 0: neighbors.append((r1, c1 - 1))
            if r1 + 1 < n: neighbors.append((r1 + 1, c1))
            if r1 - 1 >= 0: neighbors.append((r1 - 1, c1))
            
            random.shuffle(neighbors)
            
            for nr, nc in neighbors:
                if (nr, nc) == (r2, c2):
                    continue
                
                # Swap board[r2][c2] với board[nr][nc]
                other_val = board[nr][nc]
                
                # Đếm cặp trước swap
                old_pairs = current_pairs
                
                # Thực hiện swap
                board[r2][c2], board[nr][nc] = board[nr][nc], board[r2][c2]
                
                # Cập nhật pos
                pos[v] = [(r1, c1), (nr, nc)]
                pos[other_val] = [p if p != (nr, nc) else (r2, c2) for p in pos[other_val]]
                
                new_pairs = count_pairs(board)
                
                if new_pairs > old_pairs:
                    current_pairs = new_pairs
                    break
                else:
                    # Undo swap
                    board[r2][c2], board[nr][nc] = board[nr][nc], board[r2][c2]
                    pos[v] = [(r1, c1), (r2, c2)]
                    pos[other_val] = [p if p != (r2, c2) else (nr, nc) for p in pos[other_val]]
        
        if current_pairs >= target_pairs:
            return board
        
        if current_pairs > best_pairs:
            best_pairs = current_pairs
            best_board = [row[:] for row in board]
    
    print(f"   ⚠ Chỉ tạo được {best_pairs}/{target_pairs} cặp")
    return best_board


def generate_problem(n: int, start_time: int = 0, target_pairs: int = 0) -> dict:
    """
    Sinh đề bài Procon 2025 theo định dạng JSON.
    
    Args:
        n: Kích thước bảng
        start_time: Thời gian UNIX
        target_pairs: Số cặp đôi mong muốn (0 = ngẫu nhiên)
    """
    if target_pairs > 0:
        board = generate_board_with_pairs(n, target_pairs)
    else:
        board = generate_board(n)
    
    return {
        "startsAt": start_time,
        "problem": {
            "field": {
                "size": n,
                "entities": board
            }
        }
    }


def save_problem(problem: dict, filename: str):
    with open(filename, 'w', encoding='utf-8') as f:
        json.dump(problem, f, indent=2, ensure_ascii=False)
    print(f"✓ Đã lưu đề bài vào: {filename}")


def generate_all_sizes(output_dir: str = "problems"):
    Path(output_dir).mkdir(exist_ok=True)
    print("=" * 60)
    print("SINH ĐỀ BÀI PROCON 2025")
    print("=" * 60)
    for n in range(4, 25, 2):
        print(f"\n📋 Kích thước: {n}×{n}")
        problem = generate_problem(n, start_time=int(time.time()))
        board = problem["problem"]["field"]["entities"]
        initial_pairs = count_pairs(board)
        max_possible_pairs = n * n // 2 - 1
        print(f"   Số cặp đôi ban đầu: {initial_pairs}")
        print(f"   Số cặp đôi tối đa có thể: {max_possible_pairs}")
        filename = f"{output_dir}/problem_{n}x{n}.json"
        save_problem(problem, filename)
    print("\n" + "=" * 60)
    print(f"✅ Hoàn thành! Đã sinh {len(range(4, 25, 2))} đề bài.")
    print("=" * 60)


def generate_single_size(n: int, output_file: str = None, target_pairs: int = 0):
    """
    Sinh đề bài cho một kích thước cụ thể.
    
    Args:
        n: Kích thước bảng
        output_file: Tên file để lưu
        target_pairs: Số cặp đôi mong muốn (0 = ngẫu nhiên)
    """
    print("=" * 60)
    pair_info = f" - {target_pairs} cặp" if target_pairs > 0 else ""
    print(f"SINH ĐỀ BÀI PROCON 2025 - Kích thước {n}×{n}{pair_info}")
    print("=" * 60)
    
    problem = generate_problem(n, start_time=int(time.time()), target_pairs=target_pairs)
    
    board = problem["problem"]["field"]["entities"]
    initial_pairs = count_pairs(board)
    max_possible_pairs = n * n // 2 - 1
    
    print(f"\n📊 Thông tin:")
    print(f"   Kích thước: {n}×{n}")
    print(f"   Số ô: {n * n}")
    print(f"   Giá trị: 0 đến {n * n // 2 - 1}")
    print(f"   Số cặp đôi ban đầu: {initial_pairs}")
    print(f"   Số cặp đôi tối đa có thể: {max_possible_pairs}")
    
    if output_file is None:
        output_file = f"problem_{n}x{n}.json"
    
    save_problem(problem, output_file)
    print("=" * 60)


if __name__ == "__main__":
    import sys
    
    random.seed()
    
    # Hỗ trợ: python generate_problem.py [--pairs N]
    target = 0
    for i, arg in enumerate(sys.argv):
        if arg == "--pairs" and i + 1 < len(sys.argv):
            target = int(sys.argv[i + 1])
    
    generate_single_size(24, output_file="input.json", target_pairs=target)
