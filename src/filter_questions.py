#!/usr/bin/env python3
"""
Filter questions by match_id from API response JSON
Usage: python filter_questions.py [input_file] [match_id]
"""

import json
import sys
from collections import defaultdict

def load_json(filename):
    """Load JSON from file"""
    try:
        with open(filename, 'r', encoding='utf-8') as f:
            return json.load(f)
    except Exception as e:
        print(f"Error loading {filename}: {e}")
        return None

def filter_by_match(data, match_id=None):
    """Filter questions by match_id"""
    if isinstance(data, dict) and 'data' in data:
        questions = data['data']
    elif isinstance(data, list):
        questions = data
    else:
        print("Error: Unexpected data format")
        return {}
    
    # Group by match_id
    by_match = defaultdict(list)
    
    for q in questions:
        if isinstance(q, dict):
            mid = q.get('match_id')
            if mid is not None:
                by_match[mid].append({
                    'id': q.get('id'),
                    'name': q.get('name'),
                    'match_id': mid,
                    'order': q.get('order', 0)
                })
    
    # Sort each match's questions by order/id
    for mid in by_match:
        by_match[mid].sort(key=lambda x: (x.get('order', 0), x.get('id', 0)))
    
    if match_id is not None:
        return {match_id: by_match.get(match_id, [])}
    else:
        return dict(by_match)

def print_summary(by_match):
    """Print summary of questions grouped by match"""
    print("\n" + "="*80)
    print("QUESTIONS GROUPED BY MATCH_ID")
    print("="*80 + "\n")
    
    for match_id in sorted(by_match.keys()):
        questions = by_match[match_id]
        print(f"Match ID: {match_id}")
        print(f"  Total Questions: {len(questions)}")
        print(f"  Questions:")
        for q in questions:
            print(f"    - ID {q['id']:3d}: {q['name']}")
        print()

def print_json_output(by_match):
    """Print as JSON"""
    output = {}
    for match_id, questions in by_match.items():
        output[str(match_id)] = [q['id'] for q in questions]
    
    print("\n" + "="*80)
    print("JSON FORMAT (Match ID -> Question IDs)")
    print("="*80 + "\n")
    print(json.dumps(output, indent=2))

def main():
    # Parse arguments
    input_file = 'output.json'
    match_id = None
    
    if len(sys.argv) > 1:
        input_file = sys.argv[1]
    if len(sys.argv) > 2:
        try:
            match_id = int(sys.argv[2])
        except ValueError:
            print(f"Error: match_id must be an integer, got '{sys.argv[2]}'")
            sys.exit(1)
    
    # Load data
    print(f"Loading {input_file}...")
    data = load_json(input_file)
    if data is None:
        sys.exit(1)
    
    # Filter
    by_match = filter_by_match(data, match_id)
    
    if not by_match:
        print(f"No questions found" + (f" for match_id {match_id}" if match_id else ""))
        sys.exit(0)
    
    # Print results
    print_summary(by_match)
    print_json_output(by_match)
    
    # Statistics
    total_questions = sum(len(q) for q in by_match.values())
    print("\n" + "="*80)
    print(f"STATISTICS")
    print("="*80)
    print(f"Total Matches: {len(by_match)}")
    print(f"Total Questions: {total_questions}")
    print()

if __name__ == '__main__':
    main()





