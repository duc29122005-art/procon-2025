// Ví dụ Code: Quá trình Ghép Cặp
// Đây là ví dụ minh họa cách code hoạt động, không phải code thực tế

#include <iostream>
#include <vector>
#include <queue>

// Giả sử ta có grid 4x4 với các entity
// Entity 0: ở (0,0) và (2,0)
// Entity 1: ở (0,1) và (2,1)
// ...

void example_pairing_process() {
    // ============================================
    // BƯỚC 1: Khởi tạo State
    // ============================================
    
    int N = 4;
    
    // Grid ban đầu
    std::vector<std::vector<int>> entity = {
        {0, 1, 2, 3},
        {4, 5, 6, 7},
        {0, 1, 2, 3},
        {4, 5, 6, 7}
    };
    
    // entity_to_poses: lưu 2 vị trí của mỗi entity
    std::vector<std::pair<Pos, Pos>> entity_to_poses(8);
    entity_to_poses[0] = {Pos(0,0), Pos(2,0)};  // Entity 0
    entity_to_poses[1] = {Pos(0,1), Pos(2,1)};  // Entity 1
    // ...
    
    // ban: đánh dấu vị trí đã được xác nhận
    std::vector<std::vector<int>> ban(N, std::vector<int>(N, 0));
    
    // pair_num: số cặp đã ghép (L1dist = 1)
    int pair_num = 0;
    for (auto& pq : entity_to_poses) {
        if (pq.first.L1dist(pq.second) == 1) {
            pair_num++;
        }
    }
    // pair_num = 0 (chưa có cặp nào)
    
    // tp_tq_table: danh sách các cặp cần ghép
    std::vector<std::pair<Pos, Pos>> tp_tq_table = {
        {Pos(0,0), Pos(2,0)},  // Cặp 0: Entity 0
        {Pos(0,1), Pos(2,1)},  // Cặp 1: Entity 1
        // ...
    };
    
    int tp_tq_table_id = 0;
    
    // ============================================
    // BƯỚC 2: Ghép cặp đầu tiên (Entity 0)
    // ============================================
    
    // 2.1. Chọn cặp mục tiêu
    Pos tp = tp_tq_table[tp_tq_table_id].first;   // (0,0)
    Pos tq = tp_tq_table[tp_tq_table_id].second;  // (2,0)
    
    std::cout << "Ghép cặp Entity 0:\n";
    std::cout << "  tp = (" << tp.y << "," << tp.x << ")\n";
    std::cout << "  tq = (" << tq.y << "," << tq.x << ")\n";
    std::cout << "  Khoảng cách L1 = " << tp.L1dist(tq) << "\n";
    // Khoảng cách = |0-2| + |0-0| = 2 (cần giảm xuống 1)
    
    // 2.2. BFS tìm chuỗi actions
    // (Trong code thực tế, đây là hàm bfs_actions())
    std::vector<Action> actions = find_actions_to_pair(tp, tq, entity, ban);
    // Giả sử tìm được: [Action(0,0,2), Action(0,1,2)]
    
    std::cout << "  Tìm được " << actions.size() << " actions\n";
    
    // 2.3. Thực hiện actions
    for (auto action : actions) {
        advance(action, entity, entity_to_poses, pair_num);
        // Xoay subgrid và cập nhật entity_to_poses
    }
    
    // Sau khi thực hiện, kiểm tra:
    auto& [p, q] = entity_to_poses[0];
    std::cout << "  Sau khi thực hiện:\n";
    std::cout << "    Entity 0 ở (" << p.y << "," << p.x << ") và (" 
              << q.y << "," << q.x << ")\n";
    std::cout << "    Khoảng cách = " << p.L1dist(q) << "\n";
    // Giả sử bây giờ khoảng cách = 1 ✓
    
    // 2.4. Xác nhận vị trí
    assert(entity[p.y][p.x] == entity[q.y][q.x]);  // Cùng entity
    
    confirm_pos(p, entity, entity_to_poses, ban);
    // ban[p.y][p.x] = 1
    // entity_to_confirm_num[entity[p.y][p.x]]++
    
    confirm_pos(q, entity, entity_to_poses, ban);
    // ban[q.y][q.x] = 1
    // entity_to_confirm_num[entity[q.y][q.x]]++
    
    pair_num++;  // pair_num = 1
    
    std::cout << "  Đã xác nhận:\n";
    std::cout << "    ban[" << p.y << "][" << p.x << "] = 1\n";
    std::cout << "    ban[" << q.y << "][" << q.x << "] = 1\n";
    std::cout << "    pair_num = " << pair_num << "\n";
    
    // 2.5. Rotation bổ sung (nếu có)
    // Thực hiện rotation từ rot_actions_table[tp_tq_table_id]
    
    // 2.6. Chuyển sang cặp tiếp theo
    tp_tq_table_id++;
    
    // ============================================
    // BƯỚC 3: Ghép cặp tiếp theo (Entity 1)
    // ============================================
    
    tp = tp_tq_table[tp_tq_table_id].first;   // (0,1)
    tq = tp_tq_table[tp_tq_table_id].second;  // (2,1)
    
    std::cout << "\nGhép cặp Entity 1:\n";
    std::cout << "  tp = (" << tp.y << "," << tp.x << ")\n";
    std::cout << "  tq = (" << tq.y << "," << tq.x << ")\n";
    
    // BFS phải tránh các vị trí đã bị ban
    // ban[p.y][p.x] = 1 và ban[q.y][q.x] = 1 từ bước trước
    
    actions = find_actions_to_pair(tp, tq, entity, ban);
    // BFS sẽ không chọn actions chứa vị trí đã bị ban
    
    // ... tiếp tục tương tự ...
}

// ============================================
// Hàm BFS tìm actions (pseudo-code)
// ============================================

std::vector<Action> find_actions_to_pair(
    const Pos& tp, const Pos& tq,
    const std::vector<std::vector<int>>& entity,
    const std::vector<std::vector<int>>& ban) {
    
    // Kiểm tra nếu đã cùng entity và khoảng cách = 1
    if (entity[tp.y][tp.x] == entity[tq.y][tq.x] && 
        tp.L1dist(tq) == 1) {
        return {};  // Đã ghép được, không cần action
    }
    
    // BFS trong không gian (p, q)
    std::queue<std::pair<Pos, Pos>> q;
    std::map<std::pair<Pos, Pos>, Action> parent;
    
    q.push({tp, tq});
    parent[{tp, tq}] = Action(-1, -1, -1);  // Root
    
    while (!q.empty()) {
        auto [p, r] = q.front();
        q.pop();
        
        // Thử tất cả các actions có thể
        for (int x = 0; x < N; x++) {
            for (int y = 0; y < N; y++) {
                for (int n = 2; n < N; n++) {
                    if (x + n > N || y + n > N) break;
                    
                    Action a(x, y, n);
                    
                    // Kiểm tra ban
                    if (has_ban_in_action(a, ban)) continue;
                    
                    // Tính vị trí mới sau khi xoay
                    Pos np = p.get_pos_after_ccw(a);
                    Pos nr = r.get_pos_after_ccw(a);
                    
                    // Kiểm tra đã thăm chưa
                    if (parent.count({np, nr})) continue;
                    
                    parent[{np, nr}] = a;
                    q.push({np, nr});
                    
                    // Kiểm tra đã ghép được chưa
                    if (entity[np.y][np.x] == entity[nr.y][nr.x] &&
                        np.L1dist(nr) == 1) {
                        // Truy ngược để lấy chuỗi actions
                        return reconstruct_path({np, nr}, parent, {tp, tq});
                    }
                }
            }
        }
    }
    
    return {};  // Không tìm được
}

// ============================================
// Hàm xác nhận vị trí
// ============================================

void confirm_pos(
    const Pos& p,
    std::vector<std::vector<int>>& entity,
    std::vector<std::pair<Pos, Pos>>& entity_to_poses,
    std::vector<std::vector<int>>& ban) {
    
    int e = entity[p.y][p.x];
    
    // Tăng số lượng vị trí đã xác nhận của entity e
    // entity_to_confirm_num[e]++
    // (Tối đa 2)
    
    // Đánh dấu vị trí đã bị ban
    ban[p.y][p.x] = 1;
    
    std::cout << "  Xác nhận vị trí (" << p.y << "," << p.x 
              << ") của entity " << e << "\n";
}

// ============================================
// Hàm thực hiện action
// ============================================

void advance(
    const Action& action,
    std::vector<std::vector<int>>& entity,
    std::vector<std::pair<Pos, Pos>>& entity_to_poses,
    int& pair_num) {
    
    auto [ax, ay, an] = action.decode();
    
    // 1. Reset: Xóa vị trí cũ trong entity_to_poses
    for (int y = ay; y < ay + an; y++) {
        for (int x = ax; x < ax + an; x++) {
            auto& [p, q] = entity_to_poses[entity[y][x]];
            if (p.L1dist(q) == 1) pair_num--;
            if (p == Pos(y, x)) p = Pos();
            if (q == Pos(y, x)) q = Pos();
        }
    }
    
    // 2. Xoay grid
    cw_grid(entity, action);
    
    // 3. Set: Cập nhật vị trí mới trong entity_to_poses
    for (int y = ay; y < ay + an; y++) {
        for (int x = ax; x < ax + an; x++) {
            auto& [p, q] = entity_to_poses[entity[y][x]];
            bool changed = false;
            if (p == Pos()) {
                p = Pos(y, x);
                changed = true;
            } else if (q == Pos()) {
                q = Pos(y, x);
                changed = true;
            }
            if (changed && p.L1dist(q) == 1) pair_num++;
            if (p > q) std::swap(p, q);
        }
    }
    
    std::cout << "  Thực hiện Action(" << ax << "," << ay << "," << an << ")\n";
}

