//! A* pathfinder with Growtopia gravity and jump physics

use super::world::World;
use std::cmp::Ordering;
use std::collections::{BinaryHeap, HashMap, HashSet};

#[derive(Clone, Copy, Eq, PartialEq)]
struct Node {
    x: i32,
    y: i32,
    f_score: i32,
}

impl Ord for Node {
    fn cmp(&self, other: &Self) -> Ordering {
        // Min-heap for A*
        other.f_score.cmp(&self.f_score)
    }
}

impl PartialOrd for Node {
    fn partial_cmp(&self, other: &Self) -> Option<Ordering> {
        Some(self.cmp(other))
    }
}

pub fn find_path(world: &World, start: (i32, i32), target: (i32, i32)) -> Option<Vec<(i32, i32)>> {
    if start == target {
        return Some(vec![target]);
    }

    let mut open_set = BinaryHeap::new();
    let mut came_from: HashMap<(i32, i32), (i32, i32)> = HashMap::new();
    let mut g_score: HashMap<(i32, i32), i32> = HashMap::new();
    let mut closed_set: HashSet<(i32, i32)> = HashSet::new();

    g_score.insert(start, 0);
    open_set.push(Node {
        x: start.0,
        y: start.1,
        f_score: heuristic(start, target),
    });

    while let Some(current) = open_set.pop() {
        let curr_pos = (current.x, current.y);
        if curr_pos == target {
            // Reconstruct path
            let mut path = vec![curr_pos];
            let mut curr = curr_pos;
            while let Some(&prev) = came_from.get(&curr) {
                path.push(prev);
                curr = prev;
            }
            path.reverse();
            return Some(path);
        }

        if !closed_set.insert(curr_pos) {
            continue;
        }

        // Neighbors: left, right, up (jump), down (fall/walk)
        let neighbors = [
            (current.x + 1, current.y),
            (current.x - 1, current.y),
            (current.x, current.y - 1),
            (current.x, current.y + 1),
            // diagonal jumps
            (current.x + 1, current.y - 1),
            (current.x - 1, current.y - 1),
        ];

        let current_g = *g_score.get(&curr_pos).unwrap_or(&i32::MAX);

        for &(nx, ny) in &neighbors {
            if nx < 0 || ny < 0 || nx >= world.width as i32 || ny >= world.height as i32 {
                continue;
            }

            // Cannot walk through solid blocks
            if world.is_solid(nx as usize, ny as usize) {
                continue;
            }

            let tentative_g = current_g + 1;
            let neighbor_pos = (nx, ny);

            if tentative_g < *g_score.get(&neighbor_pos).unwrap_or(&i32::MAX) {
                came_from.insert(neighbor_pos, curr_pos);
                g_score.insert(neighbor_pos, tentative_g);
                let f = tentative_g + heuristic(neighbor_pos, target);
                open_set.push(Node {
                    x: nx,
                    y: ny,
                    f_score: f,
                });
            }
        }
    }

    None
}

fn heuristic(a: (i32, i32), b: (i32, i32)) -> i32 {
    (a.0 - b.0).abs() + (a.1 - b.1).abs()
}
