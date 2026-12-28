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


def generate_problem(n: int, start_time: int = 0) -> dict:
    """
    Sinh đề bài Procon 2025 theo định dạng JSON.
    
    Args:
        n: Kích thước bảng
        start_time: Thời gian UNIX khi trận đấu bắt đầu (0 nếu chưa ấn định)
    
    Returns:
        Dictionary chứa đề bài theo định dạng Procon 2025
    """
    board = generate_board(n)
    
    problem = {
        "startsAt": start_time,
        "problem": {
            "field": {
                "size": n,
                "entities": board
            }
        }
    }
    
    return problem


def save_problem(problem: dict, filename: str):
    """
    Lưu đề bài vào file JSON.
    
    Args:
        problem: Dictionary chứa đề bài
        filename: Tên file để lưu
    """
    with open(filename, 'w', encoding='utf-8') as f:
        json.dump(problem, f, indent=2, ensure_ascii=False)
    print(f"✓ Đã lưu đề bài vào: {filename}")


def generate_all_sizes(output_dir: str = "problems"):
    """
    Sinh đề bài cho tất cả các kích thước hợp lệ (4, 6, 8, ..., 24).
    
    Args:
        output_dir: Thư mục để lưu các file đề bài
    """
    # Tạo thư mục nếu chưa tồn tại
    Path(output_dir).mkdir(exist_ok=True)
    
    print("=" * 60)
    print("SINH ĐỀ BÀI PROCON 2025")
    print("=" * 60)
    
    # Sinh đề cho các kích thước từ 4 đến 24 (số chẵn)
    for n in range(4, 25, 2):
        print(f"\n📋 Kích thước: {n}×{n}")
        
        # Sinh đề bài
        problem = generate_problem(n, start_time=int(time.time()))
        
        # Đếm số cặp đôi ban đầu
        board = problem["problem"]["field"]["entities"]
        initial_pairs = count_pairs(board)
        max_possible_pairs = n * n // 2 - 1
        
        print(f"   Số cặp đôi ban đầu: {initial_pairs}")
        print(f"   Số cặp đôi tối đa có thể: {max_possible_pairs}")
        
        # Lưu file
        filename = f"{output_dir}/problem_{n}x{n}.json"
        save_problem(problem, filename)
    
    print("\n" + "=" * 60)
    print(f"✅ Hoàn thành! Đã sinh {len(range(4, 25, 2))} đề bài.")
    print(f"📁 Các file được lưu trong thư mục: {output_dir}/")
    print("=" * 60)


def generate_single_size(n: int, output_file: str = None):
    """
    Sinh đề bài cho một kích thước cụ thể.
    
    Args:
        n: Kích thước bảng
        output_file: Tên file để lưu (nếu None, sẽ tự động tạo tên)
    """
    print("=" * 60)
    print(f"SINH ĐỀ BÀI PROCON 2025 - Kích thước {n}×{n}")
    print("=" * 60)
    
    # Sinh đề bài
    problem = generate_problem(n, start_time=int(time.time()))
    
    # Đếm số cặp đôi ban đầu
    board = problem["problem"]["field"]["entities"]
    initial_pairs = count_pairs(board)
    max_possible_pairs = n * n // 2 - 1
    
    print(f"\n📊 Thông tin:")
    print(f"   Kích thước: {n}×{n}")
    print(f"   Số ô: {n * n}")
    print(f"   Giá trị: 0 đến {n * n // 2 - 1}")
    print(f"   Số cặp đôi ban đầu: {initial_pairs}")
    print(f"   Số cặp đôi tối đa có thể: {max_possible_pairs}")
    
    # Lưu file
    if output_file is None:
        output_file = f"problem_{n}x{n}.json"
    
    save_problem(problem, output_file)
    print("=" * 60)


if __name__ == "__main__":
    import argparse
    
    parser = argparse.ArgumentParser(
        description="Sinh đề bài Procon 2025",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Ví dụ sử dụng:
  # Sinh tất cả các kích thước (4, 6, 8, ..., 24)
  python generate_problem.py --all
  
  # Sinh đề bài kích thước 8×8
  python generate_problem.py --size 8
  
  # Sinh đề bài kích thước 12×12 và lưu vào file cụ thể
  python generate_problem.py --size 12 --output my_problem.json
  
  # Sinh tất cả và lưu vào thư mục cụ thể
  python generate_problem.py --all --dir my_problems
        """
    )
    
    parser.add_argument(
        "--all",
        action="store_true",
        help="Sinh đề bài cho tất cả các kích thước (4, 6, 8, ..., 24)"
    )
    
    parser.add_argument(
        "--size", "-s",
        type=int,
        help="Kích thước bảng (phải là số chẵn, 4 ≤ n ≤ 24)"
    )
    
    parser.add_argument(
        "--output", "-o",
        type=str,
        help="Tên file output (chỉ dùng với --size)"
    )
    
    parser.add_argument(
        "--dir", "-d",
        type=str,
        default="problems",
        help="Thư mục để lưu các file đề bài (mặc định: problems)"
    )
    
    args = parser.parse_args()
    
    # Thiết lập seed ngẫu nhiên
    random.seed()
    
    if args.all:
        # Sinh tất cả các kích thước
        generate_all_sizes(output_dir=args.dir)
    elif args.size:
        # Sinh một kích thước cụ thể
        try:
            generate_single_size(args.size, output_file=args.output)
        except ValueError as e:
            print(f"❌ Lỗi: {e}")
    else:
        # Mặc định: sinh tất cả
        print("💡 Không có tham số, sinh tất cả các kích thước...")
        print("   (Dùng --help để xem hướng dẫn)\n")
        generate_all_sizes(output_dir=args.dir)
