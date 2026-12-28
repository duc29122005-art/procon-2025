import tkinter as tk
from tkinter import ttk, messagebox, filedialog
import json
import os
import subprocess
import threading
from pathlib import Path
import requests
import urllib3
import signal
import time
from urllib.parse import quote_plus
from typing import Any
import certifi
from datetime import datetime, timezone

# Project root directory (parent of src/)
PROJECT_ROOT = Path(__file__).parent.parent.absolute()

class PuzzleGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("Puzzle Solver GUI")
        self.root.geometry("1200x800")
        
        # Variables
        self.get_api_url = tk.StringVar(value="hunhung")
        self.post_api_url = tk.StringVar(value="hunhung")
        self.match_id = tk.StringVar(value="1")
        self.question_id = tk.StringVar(value="")
        self.authorization_token = tk.StringVar(value="user04")
        self.verify_ssl = tk.BooleanVar(value=True)
        self.ca_bundle_path = tk.StringVar(value="")
        self.selected_strategy = tk.StringVar(value="12down.exe")
        self.current_puzzle = None
        self.canvas = None
        self.cell_size = 15  # Reduced from 30
        self.grid_size_label = None

        
        # Path configuration
        self.data_dir = PROJECT_ROOT / "data"
        self.bin_dir = PROJECT_ROOT / "bin"
        self.solvers_dir = self.bin_dir / "solvers"
        
        # Create data directory if it doesn't exist
        self.data_dir.mkdir(parents=True, exist_ok=True)
        
        # Auto-detect available strategies based on platform
        self.strategies = self._detect_strategies()
        
        # Initialize the UI
        self.setup_ui()
    def _detect_strategies(self):
        """Auto-detect available solver executables in bin/ and solvers/ directories"""
        strategies = []
        
        # List of strategy base names (without extension)
        strategy_names = [
            "12down", "14", "16", "18", "20", "22", "24",
            "emergency", "manual1", "manual2", "checker"
        ]
        
        # Check solvers directory
        if self.solvers_dir.exists():
            for name in strategy_names:
                # Try with .exe extension (Windows)
                exe_file = self.solvers_dir / f"{name}.exe"
                # Try without extension (Linux)
                plain_file = self.solvers_dir / name
                
                if exe_file.exists() and exe_file.is_file():
                    strategies.append(f"{name}.exe")
                elif plain_file.exists() and plain_file.is_file():
                    strategies.append(name)
        
        # Check bin directory for manual executables
        if self.bin_dir.exists():
            for name in ["manual1", "manual2", "checker", "emergency"]:
                # Try with .exe extension (Windows)
                exe_file = self.bin_dir / f"{name}.exe"
                # Try without extension (Linux)
                plain_file = self.bin_dir / name
                
                if exe_file.exists() and exe_file.is_file():
                    if f"{name}.exe" not in strategies:
                        strategies.append(f"{name}.exe")
                elif plain_file.exists() and plain_file.is_file():
                    if name not in strategies:
                        strategies.append(name)
        
        # Fallback if no strategies found
        if not strategies:
            strategies = [
                "12down.exe", "14.exe", "16.exe", "18.exe", "20.exe", 
                "22.exe", "24.exe", "emergency.exe", "manual1.exe", "manual2.exe"
            ]
        
        return strategies
        
    def setup_ui(self):
        # Configure styles
        style = ttk.Style()
        # 30% larger fonts and padding for controls
        style.configure('TButton', font=('TkDefaultFont', 12), padding=(8,6))   # Buttons: ~30% larger
        style.configure('TLabel', font=('TkDefaultFont', 12))                   # Labels: ~30% larger
        style.configure('TEntry', font=('TkDefaultFont', 12), padding=(6,6,6,6))
        style.configure('TCombobox', font=('TkDefaultFont', 12), padding=(6,6,6,6))
        # Improve dropdown list font for Combobox (best effort; may vary by OS theme)
        try:
            self.root.option_add("*TCombobox*Listbox*Font", ("TkDefaultFont", 12))
            self.root.option_add("*Combobox*Listbox*Font", ("TkDefaultFont", 12))
        except Exception:
            pass
        
        # Main container
        main_frame = ttk.Frame(self.root)
        main_frame.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)
        
        # ===== API Configuration Section =====
        api_frame = ttk.LabelFrame(main_frame, text="API Configuration", padding=10)
        api_frame.pack(fill=tk.X, pady=(0, 10))
        
        # GET API
        ttk.Label(api_frame, text="GET API URL:").grid(row=0, column=0, sticky=tk.W, padx=5, pady=5)
        ttk.Entry(api_frame, textvariable=self.get_api_url, width=50).grid(row=0, column=1, sticky=tk.EW, padx=5, pady=5)
        
        # POST API
        ttk.Label(api_frame, text="POST API URL:").grid(row=1, column=0, sticky=tk.W, padx=5, pady=5)
        ttk.Entry(api_frame, textvariable=self.post_api_url, width=50).grid(row=1, column=1, sticky=tk.EW, padx=5, pady=5)
        
        # Authorization Token
        ttk.Label(api_frame, text="Authorization Token:").grid(row=2, column=0, sticky=tk.W, padx=5, pady=5)
        ttk.Entry(api_frame, textvariable=self.authorization_token, width=50, show="*").grid(row=2, column=1, sticky=tk.EW, padx=5, pady=5)
        
        api_frame.columnconfigure(1, weight=1)

        # SSL Options
        ssl_frame = ttk.Frame(api_frame)
        ssl_frame.grid(row=3, column=0, columnspan=2, sticky=tk.EW, padx=5, pady=(5,0))
        
        self.verify_ssl_chk = ttk.Checkbutton(ssl_frame, text="Verify SSL certificate", variable=self.verify_ssl)
        self.verify_ssl_chk.pack(side=tk.LEFT)
        
        ttk.Label(ssl_frame, text="CA bundle (.pem):").pack(side=tk.LEFT, padx=(15,5))
        self.ca_entry = ttk.Entry(ssl_frame, textvariable=self.ca_bundle_path, width=40)
        self.ca_entry.pack(side=tk.LEFT, fill=tk.X, expand=True)
        ttk.Button(ssl_frame, text="Browse", command=self.browse_ca_bundle).pack(side=tk.LEFT, padx=5)
        
        api_frame.columnconfigure(1, weight=1)
        
        # ===== Puzzle Control Section =====
        control_frame = ttk.LabelFrame(main_frame, text="Puzzle Control", padding=10)
        control_frame.pack(fill=tk.X, pady=(0, 10))
        
        # Match ID
        ttk.Label(control_frame, text="Match ID:").grid(row=0, column=0, sticky=tk.W, padx=5, pady=5)
        ttk.Entry(control_frame, textvariable=self.match_id, width=10).grid(row=0, column=1, sticky=tk.W, padx=5, pady=5)
        
        # Get Questions Button
        ttk.Button(control_frame, text="Get Questions", command=self.get_questions_by_match).grid(row=0, column=2, padx=8, pady=8)
        
        # Question ID Selection
        ttk.Label(control_frame, text="Question ID:").grid(row=0, column=3, sticky=tk.W, padx=5, pady=5)
        self.question_combo = ttk.Combobox(control_frame, textvariable=self.question_id, state="readonly", width=15)
        self.question_combo.grid(row=0, column=4, sticky=tk.W, padx=5, pady=5)
        self.question_combo.bind("<<ComboboxSelected>>", lambda e: self.load_selected_question())
        
        # Load from File Button
        ttk.Button(control_frame, text="Load from File", command=self.load_from_file).grid(row=0, column=5, padx=8, pady=8)
        
        # Right box to hold countdown and keep it at far right
        right_box = ttk.Frame(control_frame)
        right_box.grid(row=0, column=6, columnspan=2, sticky=tk.EW)
        control_frame.columnconfigure(6, weight=1)
        
        self.countdown_label = ttk.Label(right_box, text="Countdown: --:--:--", width=22,
                                         anchor="e", font=("Arial", 12, "bold"), foreground="red")
        self.countdown_label.pack(side=tk.RIGHT, padx=15, pady=5)
        
        # Strategy Selection
        ttk.Label(control_frame, text="Strategy:").grid(row=1, column=0, sticky=tk.W, padx=5, pady=5)
        strategy_combo = ttk.Combobox(control_frame, textvariable=self.selected_strategy, 
                                      values=self.strategies, state="readonly", width=20)
        strategy_combo.grid(row=1, column=1, sticky=tk.W, padx=5, pady=5)

        # Solve Button
        self.solve_button = ttk.Button(control_frame, text="Solve", command=self.solve_puzzle)
        self.solve_button.grid(row=1, column=2, padx=8, pady=8)
        
        # Submit Button
        # Submit Button with [S] hotkey hint
        self.submit_button = ttk.Button(control_frame, text="Submit (POST) [S]", command=self.submit_puzzle)
        self.submit_button.grid(row=1, column=3, padx=8, pady=8)
        
        # Bind global 's' key to submit (ignores typing in Entry/Text/Combobox)
        def _submit_from_hotkey(event, self=self):
            try:
                w = self.root.focus_get()
                wc = w.winfo_class() if w else ''
                if wc in ('Entry', 'TEntry', 'Text', 'TCombobox'):
                    return
            except Exception:
                pass
            self.submit_puzzle()
        self.root.bind_all('<KeyPress-s>', _submit_from_hotkey)
        self.root.bind_all('<KeyPress-S>', _submit_from_hotkey)
        
        # Make only the spacer column expandable so controls don't overlap
        control_frame.columnconfigure(1, weight=0)
        control_frame.columnconfigure(6, weight=1)
        
        # Paned window to resize Grid (top) vs Status (bottom)
        self.main_pane = tk.PanedWindow(main_frame, orient=tk.VERTICAL, sashwidth=8, sashrelief='raised')
        self.main_pane.pack(fill=tk.BOTH, expand=True)
        self.main_pane.config(sashcursor='sb_v_double_arrow')

        # ===== Puzzle Display Section =====
        display_frame = ttk.LabelFrame(self.main_pane, text="Puzzle Grid", padding=10)
        self.main_pane.add(display_frame, minsize=200)
        
        # Grid size label
        size_label_frame = ttk.Frame(display_frame)
        size_label_frame.pack(fill=tk.X, pady=(0, 5))
        
        self.grid_size_label = ttk.Label(size_label_frame, text="Grid Size: N/A", 
                                         font=("Arial", 12, "bold"))
        self.grid_size_label.pack(side=tk.LEFT)
        
        # Canvas for puzzle grid with scrollbars
        canvas_frame = ttk.Frame(display_frame)
        canvas_frame.pack(fill=tk.BOTH, expand=True)
        
        # Horizontal scrollbar
        h_scrollbar = ttk.Scrollbar(canvas_frame, orient=tk.HORIZONTAL)
        h_scrollbar.pack(side=tk.BOTTOM, fill=tk.X)
        
        # Vertical scrollbar
        v_scrollbar = ttk.Scrollbar(canvas_frame, orient=tk.VERTICAL)
        v_scrollbar.pack(side=tk.RIGHT, fill=tk.Y)
        
        # Canvas for puzzle grid
        self.canvas = tk.Canvas(canvas_frame, bg="white", height=300, width=600,
                               xscrollcommand=h_scrollbar.set, yscrollcommand=v_scrollbar.set)
        self.canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        
        h_scrollbar.config(command=self.canvas.xview)
        v_scrollbar.config(command=self.canvas.yview)
        
        # ===== Status + Terminal Section =====
        status_frame = ttk.LabelFrame(self.main_pane, text="Status", padding=10)
        self.main_pane.add(status_frame, minsize=150)

        # Paned window to resize Log (left) vs Terminal (right)
        status_pane = tk.PanedWindow(status_frame, orient=tk.HORIZONTAL, sashwidth=8, sashrelief='raised')
        status_pane.pack(fill=tk.BOTH, expand=True)
        status_pane.config(sashcursor='sb_h_double_arrow')

        # Left: Log panel
        log_frame = ttk.LabelFrame(status_pane, text="Log")
        status_pane.add(log_frame, minsize=100)

        self.status_text = tk.Text(log_frame, height=8, width=60)
        self.status_text.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        log_scrollbar = ttk.Scrollbar(log_frame, orient=tk.VERTICAL, command=self.status_text.yview)
        log_scrollbar.pack(side=tk.RIGHT, fill=tk.Y)
        self.status_text.config(yscrollcommand=log_scrollbar.set)

        # Right: Terminal panel
        terminal_frame = ttk.LabelFrame(status_pane, text="Terminal")
        status_pane.add(terminal_frame)

        # Controls above terminal (Stop button)
        terminal_controls = ttk.Frame(terminal_frame)
        terminal_controls.pack(fill=tk.X, padx=5, pady=5)

        # Timer label
        self.timer_label = ttk.Label(terminal_controls, text="00:00.0", font=("Consolas", 11, "bold"))
        self.timer_label.pack(side=tk.LEFT)

        # Checker result area (shows: Score and Rotations after solve)
        self.checker_label = ttk.Label(terminal_controls, text="", font=("Consolas", 11))
        self.checker_label.pack(side=tk.LEFT, padx=10)

        self.stop_button = ttk.Button(terminal_controls, text="Stop (Ctrl+C)", command=self.stop_process, state=tk.DISABLED)
        self.stop_button.pack(side=tk.RIGHT, padx=8, pady=8)

        self.terminal_text = tk.Text(terminal_frame, height=8, width=60, background="#111", foreground="#0f0")
        self.terminal_text.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=(5,0), pady=(0,5))

        terminal_scrollbar = ttk.Scrollbar(terminal_frame, orient=tk.VERTICAL, command=self.terminal_text.yview)
        terminal_scrollbar.pack(side=tk.RIGHT, fill=tk.Y, pady=(0,5))
        self.terminal_text.config(yscrollcommand=terminal_scrollbar.set)

        # Runtime process handle
        self.proc = None
        
        # Timer state
        self.timer_start = None
        self.timer_after_id = None
        
        # Countdown timer state
        self.match_end_time = None
        self.countdown_after_id = None
        
    def browse_ca_bundle(self):
        try:
            path = filedialog.askopenfilename(title='Select CA bundle (.pem)', filetypes=[('PEM/CRT files','*.pem;*.crt'), ('All files','*.*')])
            if path:
                self.ca_bundle_path.set(path)
        except Exception as e:
            messagebox.showerror('Error', f'Failed to select file: {e}')

    def _get_requests_verify(self):
        try:
            if self.verify_ssl.get():
                path = (self.ca_bundle_path.get() or '').strip()
                if path:
                    return path
                try:
                    return certifi.where()
                except Exception:
                    return True
            else:
                try:
                    urllib3.disable_warnings(urllib3.exceptions.InsecureRequestWarning)
                except Exception:
                    pass
                return False
        except Exception:
            return True

    def get_questions_by_match(self):
        """Fetch all questions for a specific match_id from API (or all questions if no match_id provided)"""
        try:
            match_id = self.match_id.get().strip()
            
            api_url = self.get_api_url.get().strip()
            token = self.authorization_token.get().strip()
            
            headers_base = {
                "Accept": "application/json",
                "ngrok-skip-browser-warning": "1"
            }
            
            # Build header with Procon-Token
            header_variants = []
            if token:
                header_variants.append({**headers_base, "Procon-Token": token})
            else:
                header_variants.append(headers_base)
            
            if match_id:
                self.log_status(f"Fetching questions for Match ID: {match_id}")
            else:
                self.log_status("Fetching all questions from API")
            
            resp = None
            data = None
            last_status = None
            last_text = None
            
            for headers in header_variants:
                try:
                    resp = requests.get(api_url, headers=headers, timeout=15, verify=self._get_requests_verify())
                except Exception as re:
                    messagebox.showerror("Error", f"Request error: {re}")
                    self.log_status(f"✗ Request error: {re}")
                    continue
                last_status = resp.status_code
                last_text = resp.text[:200]
                if resp.status_code == 200:
                    try:
                        data = resp.json()
                        break
                    except Exception as je:
                        messagebox.showerror("Error", f"JSON parse error: {je}")
                        self.log_status(f"✗ JSON parse error: {je}")
                        return
            
            if data is None:
                messagebox.showerror("Error", f"HTTP {last_status}: {last_text}")
                self.log_status(f"✗ HTTP {last_status}")
                return
            
            # Get all questions
            questions = []
            
            # Debug: Log the response structure
            self.log_status(f"API Response type: {type(data)}")
            self.log_status(f"API Response keys: {data.keys() if isinstance(data, dict) else 'N/A'}")
            self.log_status(f"API Response preview: {str(data)[:300]}")
            
            # Handle different API response formats
            if isinstance(data, dict) and 'problem' in data:
                # Single question format: {'problem': {...}, 'startsAt': ...}
                # Wrap it as a single-item list
                all_questions = [data]
                self.log_status("✓ Detected single question format")
            elif isinstance(data, dict) and 'data' in data:
                # List format with 'data' wrapper: {'data': [{...}, {...}]}
                all_questions = data['data']
                self.log_status("✓ Detected list format with 'data' wrapper")
            elif isinstance(data, list):
                # Direct list format: [{...}, {...}]
                all_questions = data
                self.log_status("✓ Detected direct list format")
            else:
                messagebox.showerror("Error", f"Unexpected API response format. Type: {type(data)}, Keys: {data.keys() if isinstance(data, dict) else 'N/A'}")
                return
            
            # Filter by match_id if provided
            if match_id:
                match_id_int = int(match_id)
                for q in all_questions:
                    if isinstance(q, dict):
                        # Only filter if question has match_id field
                        if 'match_id' in q and q.get('match_id') == match_id_int:
                            questions.append(q)
                        elif 'match_id' not in q:
                            # Question doesn't have match_id, include it anyway
                            questions.append(q)
            else:
                # No match_id provided, use all questions
                questions = [q for q in all_questions if isinstance(q, dict)]
            
            if not questions:
                if match_id:
                    messagebox.showwarning("Warning", f"No questions found for Match ID: {match_id}")
                    self.log_status(f"✗ No questions found for Match ID: {match_id}")
                else:
                    messagebox.showwarning("Warning", "No questions found in API response")
                    self.log_status("✗ No questions found in API response")
                return
            
            # Sort by id (if exists)
            questions.sort(key=lambda x: x.get('id', 0))
            
            # Update combo box with question IDs and names
            self.questions_list = questions
            
            # Generate combo values, handle missing id/name
            combo_values = []
            for i, q in enumerate(questions):
                qid = q.get('id', i+1)  # Use index+1 if no id
                qname = q.get('name', f'Question {i+1}')  # Use generic name if no name
                combo_values.append(f"{qid} - {qname}")
            
            self.question_combo['values'] = combo_values
            
            # Select first question
            if combo_values:
                self.question_combo.current(0)
                self.load_selected_question()
            
            if match_id:
                self.log_status(f"✓ Found {len(questions)} questions for Match ID: {match_id}")
            else:
                self.log_status(f"✓ Found {len(questions)} questions in total")
            
        except Exception as e:
            messagebox.showerror("Error", f"Error fetching questions: {str(e)}")
            self.log_status(f"✗ Error: {str(e)}")
    
    def load_selected_question(self):
        """Load the selected question from the combo box"""
        try:
            idx = self.question_combo.current()
            if idx < 0 or not hasattr(self, 'questions_list'):
                return
            
            question = self.questions_list[idx]
            
            # Detect question data format
            # Format 1: {'question_data': {...}} - old format
            # Format 2: {'problem': {...}} - new format  
            question_data = None
            
            if 'question_data' in question:
                # Old format
                question_data = question.get('question_data')
                if isinstance(question_data, str):
                    question_data = json.loads(question_data)
            elif 'problem' in question:
                # New format - problem is already in the question
                question_data = question.get('problem')
            
            if question_data is None:
                messagebox.showerror("Error", "No problem data found in question")
                self.log_status("✗ No problem data found")
                return
            
            # Normalize to our internal structure
            self.current_puzzle = {
                "problem": question_data
            }

            # Keep question_id as pure id (for submit)
            try:
                qid = question.get('id', idx+1)
                self.question_id.set(str(qid))
            except Exception:
                pass
            
            # Save to input.json
            input_path = self.data_dir / "input.json"
            with open(input_path, "w", encoding="utf-8") as f:
                json.dump(self.current_puzzle, f, indent=2, ensure_ascii=False)
            
            # Log with safe access to id/name
            qid = question.get('id', idx+1)
            qname = question.get('name', f'Question {idx+1}')
            self.log_status(f"✓ Loaded Question {qid}: {qname}")
            
            # Extract and start countdown from various possible fields
            # Try: startsAt (new format) or match.end_time (old format)
            if 'startsAt' in question:
                self.start_countdown(question['startsAt'])
            elif 'match' in question and 'end_time' in question['match']:
                self.start_countdown(question['match']['end_time'])
            
            self.display_puzzle()
            
        except Exception as e:
            messagebox.showerror("Error", f"Error loading question: {str(e)}")
            self.log_status(f"✗ Error: {str(e)}")
    
    def start_countdown(self, end_time_str):
        """Start/restart countdown timer based on match end_time"""
        try:
            # Stop any previous countdown to avoid multiple timers
            self.stop_countdown()

            # Handle different input formats
            # Format 1: Unix timestamp (integer or float)
            # Format 2: ISO 8601 datetime string
            
            if isinstance(end_time_str, (int, float)):
                # Unix timestamp - convert to datetime
                end_time = datetime.fromtimestamp(end_time_str, tz=timezone.utc)
                self.log_status(f"✓ Parsed timestamp: {end_time_str} -> {end_time}")
            elif isinstance(end_time_str, str):
                # Handle ISO 8601 datetime string
                # Handle both with and without timezone info
                temp_str = end_time_str
                if temp_str.endswith('Z'):
                    temp_str = temp_str[:-1] + '+00:00'
                
                # Try parsing with timezone
                try:
                    end_time = datetime.fromisoformat(temp_str)
                except Exception:
                    # Fallback: assume UTC if no timezone
                    end_time = datetime.fromisoformat(temp_str.replace('Z', ''))
                    end_time = end_time.replace(tzinfo=timezone.utc)
            else:
                self.log_status(f"✗ Unknown end_time format: {type(end_time_str)}")
                return
            
            # Ensure timezone aware
            if end_time.tzinfo is None:
                end_time = end_time.replace(tzinfo=timezone.utc)
            
            self.match_end_time = end_time
            self.log_status(f"✓ Countdown started: Match ends at {end_time}")
            self._tick_countdown()
            
        except Exception as e:
            self.log_status(f"✗ Error parsing end_time: {e}")
    
    def _tick_countdown(self):
        """Update countdown timer every second"""
        try:
            if self.match_end_time is None:
                return
            
            # Get current time in UTC
            now = datetime.now(timezone.utc)
            
            # Calculate remaining time
            time_diff = self.match_end_time - now
            
            if time_diff.total_seconds() <= 0:
                # Match has ended
                self.countdown_label.config(text="Countdown: ENDED", foreground="red")
                self.log_status("✗ Match has ended!")
                self.countdown_after_id = None
                return
            
            # Format countdown as HH:MM:SS
            total_seconds = int(time_diff.total_seconds())
            hours = total_seconds // 3600
            minutes = (total_seconds % 3600) // 60
            seconds = total_seconds % 60
            
            countdown_text = f"Countdown: {hours:02d}:{minutes:02d}:{seconds:02d}"
            
            # Change color based on remaining time
            if hours > 0:
                color = "blue"  # More than 1 hour
            elif minutes > 10:
                color = "green"  # 10-60 minutes
            elif minutes > 0:
                color = "orange"  # 1-10 minutes
            else:
                color = "red"  # Less than 1 minute
            
            self.countdown_label.config(text=countdown_text, foreground=color)
            
            # Schedule next update in 1 second
            self.countdown_after_id = self.root.after(1000, self._tick_countdown)
            
        except Exception as e:
            self.log_status(f"✗ Countdown error: {e}")
    
    def stop_countdown(self):
        """Stop the countdown timer"""
        if self.countdown_after_id:
            try:
                self.root.after_cancel(self.countdown_after_id)
            except Exception:
                pass
            self.countdown_after_id = None
        self.match_end_time = None

    def log_status(self, message):
        """Add message to status text"""
        self.status_text.insert(tk.END, message + "\n")
        self.status_text.see(tk.END)
        self.root.update()

    def append_terminal(self, text):
        """Append a line to the terminal area"""
        if hasattr(self, 'terminal_text') and self.terminal_text:
            self.terminal_text.insert(tk.END, text + "\n")
            self.terminal_text.see(tk.END)
            self.root.update_idletasks()

    def set_running_state(self, running: bool):
        """Enable/disable controls while a process is running"""
        try:
            if running:
                self.stop_button.config(state=tk.NORMAL)
                self.solve_button.config(state=tk.DISABLED)
            else:
                self.stop_button.config(state=tk.DISABLED)
                self.solve_button.config(state=tk.NORMAL)
        except Exception:
            pass

    def _format_elapsed(self, seconds: float) -> str:
        m = int(seconds // 60)
        s = int(seconds % 60)
        tenths = int((seconds - int(seconds)) * 10)
        return f"{m:02d}:{s:02d}.{tenths}"

    def start_timer(self):
        self.timer_start = time.monotonic()
        self.timer_label.config(text="00:00.0")
        # schedule first tick
        self._tick_timer()

    def _tick_timer(self):
        if self.timer_start is None:
            return
        elapsed = time.monotonic() - self.timer_start
        self.timer_label.config(text=self._format_elapsed(elapsed))
        self.timer_after_id = self.root.after(100, self._tick_timer)

    def stop_timer(self):
        if self.timer_after_id:
            try:
                self.root.after_cancel(self.timer_after_id)
            except Exception:
                pass
            self.timer_after_id = None
        if self.timer_start is not None:
            elapsed = time.monotonic() - self.timer_start
            self.timer_label.config(text=self._format_elapsed(elapsed))
            self.log_status(f"Elapsed: {self._format_elapsed(elapsed)}")
            self.timer_start = None

    def stop_process(self):
        """Try to stop the running process similar to Ctrl+C"""
        if getattr(self, 'proc', None) and self.proc.poll() is None:
            try:
                if os.name == 'nt':
                    # Send CTRL+BREAK event to the process group (graceful)
                    self.proc.send_signal(signal.CTRL_BREAK_EVENT)
                else:
                    # POSIX: SIGTERM
                    self.proc.terminate()
                self.append_terminal('^C')
                self.log_status('Stop requested for running strategy...')

                # Fallback kill after short grace period
                def _kill_later():
                    try:
                        self.proc.wait(timeout=1.5)
                    except Exception:
                        try:
                            self.proc.kill()
                            self.append_terminal('[force-kill] sent')
                        except Exception:
                            pass
                threading.Thread(target=_kill_later, daemon=True).start()
            except Exception as e:
                try:
                    self.proc.kill()
                except Exception:
                    pass
                self.log_status(f"✗ Error stopping process: {e}")

    def run_checker(self):
        """Run checker.cpp (compiled to checker.exe) with input: input.json + newline + output.json.
        Shows only two lines: Score and Rotations. Returns (score, rotations) if parsed.
        """
        try:
            inp_path = self.data_dir / "input.json"
            out_path = self.data_dir / "output.json"
            if not (os.path.exists(inp_path) and os.path.exists(out_path)):
                self.log_status("✗ Checker: input.json or output.json not found")
                return None

            # Read payloads
            with open(inp_path, 'r', encoding='utf-8') as f:
                input_json_str = f.read().strip()
            with open(out_path, 'r', encoding='utf-8') as f:
                output_json_str = f.read().strip()
            payload = input_json_str + "\n" + output_json_str + "\n"

            # Use existing checker executable only (no build)
            checker_exe = self.bin_dir / ("checker.exe" if os.name == 'nt' else "checker")
            if not checker_exe.exists():
                self.log_status("✗ checker.exe not found. Please place checker.exe next to the app.")
                return None

            # Run checker
            self.log_status("Running checker …")
            try:
                popen_kwargs = {
                    'stdin': subprocess.PIPE,
                    'stdout': subprocess.PIPE,
                    'stderr': subprocess.PIPE,
                    'text': True,
                    'encoding': 'utf-8',
                }
                if os.name == 'nt':
                    popen_kwargs['creationflags'] = subprocess.CREATE_NEW_PROCESS_GROUP
                run_cmd = [str(checker_exe)]
                proc = subprocess.Popen(run_cmd, **popen_kwargs)
                stdout_data, stderr_data = proc.communicate(input=payload)
                if stderr_data:
                    self.append_terminal("[checker err] " + stderr_data.strip())
            except Exception as e:
                self.log_status(f"✗ Checker run error: {e}")
                return None

            # Parse lines for Score and Rotations
            score_val = None
            rotations_val = None
            for line in (stdout_data or '').splitlines():
                ls = line.strip()
                if ls.startswith("Score:"):
                    score_val = ls.split(':',1)[1].strip()
                elif ls.startswith("Rotations:"):
                    rotations_val = ls.split(':',1)[1].strip()
            if score_val is not None or rotations_val is not None:
                text = []
                if score_val is not None: text.append(f"Score: {score_val}")
                if rotations_val is not None: text.append(f"Rotations: {rotations_val}")
                show = "  |  ".join(text)
                try:
                    self.checker_label.config(text=show)
                except Exception:
                    pass
                self.append_terminal("[checker] " + show)
                return (score_val, rotations_val)
            else:
                self.log_status("✗ Checker did not emit Score/Rotations")
                return None

        except Exception as e:
            self.log_status(f"✗ Checker error: {e}")
            return None
        
    def get_puzzle(self):
        """Fetch puzzle from API. Supports 3 URL styles:
        1) .../{id}
        2) ...?id={id}
        3) ... with a placeholder like .../{id} in the URL string
        """
        try:
            raw_id = self.puzzle_id.get().strip()
            base = self.get_api_url.get().strip()
            base_no_trail = base.rstrip('/')
            enc_id = quote_plus(raw_id)

            # Build candidate URLs (robust): supports base already containing id, path or query styles
            candidates = []
            if '{id}' in base:
                candidates.append(base.replace('{id}', enc_id))
            else:
                # If user already pasted a full URL (possibly with the id), try it as-is
                candidates.extend([base, base_no_trail])
                # Path styles
                candidates.append(f"{base_no_trail}/{enc_id}")
                candidates.append(f"{base_no_trail}/{enc_id}/")
                # Query style
                glue = '&' if '?' in base else '?'
                candidates.append(f"{base}{glue}id={enc_id}")

            last_status = None
            last_text = None
            data = None
            used_url = None

            headers = {"Accept": "application/json", "ngrok-skip-browser-warning": "1"}
            for u in candidates:
                self.log_status(f"Fetching puzzle from: {u}")
                try:
                    resp = requests.get(u, headers=headers, timeout=15)
                except Exception as re:
                    self.log_status(f"✗ Request error: {re}")
                    continue
                last_status = resp.status_code
                last_text = resp.text[:200]
                if resp.status_code == 200:
                    try:
                        data = resp.json()
                        used_url = u
                        break
                    except Exception as je:
                        self.log_status(f"✗ JSON parse error from {u}: {je}")
                else:
                    self.log_status(f"… got HTTP {resp.status_code} from {u}")

            if data is None:
                messagebox.showerror("Error", f"Failed to fetch puzzle. Last status: {last_status}\n{last_text}")
                self.log_status(f"✗ Error: {last_status} {last_text}")
                return

            # Normalize data to our internal structure
            normalized = self.normalize_input(data)
            if normalized is None:
                messagebox.showerror("Error", "Response JSON format is not recognized.")
                self.log_status("✗ Unrecognized puzzle JSON structure")
                return

            self.current_puzzle = normalized
            self.log_status(f"✓ Puzzle fetched successfully from: {used_url}")

            # Save to input.json
            input_path = self.data_dir / "input.json"
            with open(input_path, "w", encoding="utf-8") as f:
                json.dump(self.current_puzzle, f, indent=2, ensure_ascii=False)
            self.log_status("✓ Puzzle saved to input.json")

            self.display_puzzle()

        except Exception as e:
            messagebox.showerror("Error", f"Error fetching puzzle: {str(e)}")
            self.log_status(f"✗ Error: {str(e)}")
    
    def normalize_input(self, data):
        """
        Normalize various possible API response shapes into:
        {
          "problem": {
            "field": {"size": N, "entities": [[...],[...],...]}
          }
        }
        Returns None if cannot normalize.
        """
        try:
            # Already in expected form
            if isinstance(data, dict) and 'problem' in data and isinstance(data['problem'], dict):
                prob = data['problem']
                if 'field' in prob and isinstance(prob['field'], dict):
                    field = prob['field']
                    entities = field.get('entities')
                    size = field.get('size')
                    if isinstance(entities, list):
                        if size is None:
                            size = len(entities)
                            field['size'] = size
                        return data
            # Top-level 'field'
            if isinstance(data, dict) and 'field' in data and isinstance(data['field'], dict):
                field = data['field']
                entities = field.get('entities') or field.get('grid') or field.get('matrix')
                size = field.get('size') or field.get('n')
                if entities is None and isinstance(field, dict):
                    # sometimes just nested list
                    for k in ('entities','grid','matrix','board'):
                        if isinstance(field.get(k), list):
                            entities = field.get(k)
                            break
                if isinstance(entities, list):
                    if size is None:
                        size = len(entities)
                    return {"problem": {"field": {"size": size, "entities": entities}}}
            # Top-level entities/grid/matrix/board
            if isinstance(data, dict):
                entities = data.get('entities') or data.get('grid') or data.get('matrix') or data.get('board')
                size = data.get('size') or data.get('n')
                if isinstance(entities, list):
                    if size is None:
                        size = len(entities)
                    return {"problem": {"field": {"size": size, "entities": entities}}}
            # Pure list of lists
            if isinstance(data, list) and data and isinstance(data[0], list):
                size = len(data)
                return {"problem": {"field": {"size": size, "entities": data}}}
        except Exception as e:
            self.log_status(f"✗ normalize_input error: {e}")
        return None
    
    def load_from_file(self):
        """Load puzzle from a JSON file selected by user"""
        try:
            # Open file dialog to select JSON file
            file_path = filedialog.askopenfilename(
                title="Select Puzzle JSON File",
                filetypes=[
                    ("JSON files", "*.json"),
                    ("All files", "*.*")
                ],
                initialdir=str(self.data_dir) if self.data_dir.exists() else str(PROJECT_ROOT)
            )
            
            # If user cancelled the dialog
            if not file_path:
                return
            
            # Load the selected file
            with open(file_path, "r", encoding="utf-8") as f:
                data = json.load(f)
            
            # Normalize the data to our internal structure
            normalized = self.normalize_input(data)
            if normalized is None:
                messagebox.showerror("Error", "JSON file format is not recognized as a valid puzzle.")
                self.log_status(f"✗ Unrecognized puzzle JSON structure in: {file_path}")
                return
            
            self.current_puzzle = normalized
            
            # Save to input.json for solver to use
            # Create data directory if it doesn't exist
            self.data_dir.mkdir(parents=True, exist_ok=True)
            input_path = self.data_dir / "input.json"
            with open(input_path, "w", encoding="utf-8") as f:
                json.dump(self.current_puzzle, f, indent=2, ensure_ascii=False)
            
            self.log_status(f"✓ Puzzle loaded from: {file_path}")
            self.log_status(f"✓ Saved to input.json for solver")
            self.display_puzzle()
            
        except json.JSONDecodeError as e:
            messagebox.showerror("Error", f"Invalid JSON file: {str(e)}")
            self.log_status(f"✗ JSON decode error: {str(e)}")
        except Exception as e:
            messagebox.showerror("Error", f"Error loading puzzle: {str(e)}")
            self.log_status(f"✗ Error: {str(e)}")
    
    def display_puzzle(self):
        """Display puzzle grid on canvas"""
        if not self.current_puzzle:
            messagebox.showwarning("Warning", "No puzzle loaded")
            return
        
        try:
            field = self.current_puzzle["problem"]["field"]
            size = field["size"]
            entities = field["entities"]
            
            # Update grid size label
            self.grid_size_label.config(text=f"Grid Size: {size}×{size}")
            
            # Clear canvas
            self.canvas.delete("all")
            
            # Calculate canvas size
            canvas_width = size * self.cell_size
            canvas_height = size * self.cell_size
            
            # Create a scrollregion for the canvas
            self.canvas.config(scrollregion=(0, 0, canvas_width, canvas_height))
            
            # Draw grid
            for i in range(size):
                for j in range(size):
                    x1 = j * self.cell_size
                    y1 = i * self.cell_size
                    x2 = x1 + self.cell_size
                    y2 = y1 + self.cell_size
                    
                    # Get cell value
                    value = entities[i][j]
                    
                    # Determine color based on matching neighbors
                    color = self.get_cell_color(entities, i, j, size)
                    
                    # Draw rectangle
                    self.canvas.create_rectangle(x1, y1, x2, y2, fill=color, outline="black", width=1)
                    
                    # Draw text (value) - adjust font size based on cell size
                    font_size = max(6, self.cell_size // 3)
                    self.canvas.create_text(x1 + self.cell_size//2, y1 + self.cell_size//2, 
                                          text=str(value), font=("Arial", font_size), fill="white")
            
            self.log_status(f"✓ Puzzle displayed: {size}×{size} grid")
        except Exception as e:
            messagebox.showerror("Error", f"Error displaying puzzle: {str(e)}")
            self.log_status(f"✗ Error: {str(e)}")
    
    def get_cell_color(self, entities, row, col, size):
        """
        Determine cell color based on matching neighbors
        Green: if any neighbor has same value
        Red: if no neighbor has same value
        """
        current_value = entities[row][col]
        
        # Check all 4 neighbors (up, down, left, right)
        neighbors = []
        if row > 0:
            neighbors.append(entities[row-1][col])
        if row < size - 1:
            neighbors.append(entities[row+1][col])
        if col > 0:
            neighbors.append(entities[row][col-1])
        if col < size - 1:
            neighbors.append(entities[row][col+1])
        
        # If any neighbor has same value, color green
        if current_value in neighbors:
            return "#00AA00"  # Green
        else:
            return "#AA0000"  # Red
    
    def solve_puzzle(self):
        """Solve puzzle using the selected strategy via JSON pipe (stdin/stdout)."""
        if not self.current_puzzle:
            messagebox.showwarning("Warning", "No puzzle loaded")
            return

        if getattr(self, 'proc', None) and self.proc.poll() is None:
            messagebox.showwarning("Running", "A strategy is already running.")
            return

        try:
            strategy = self.selected_strategy.get()
            
            # Get base name (without .exe extension)
            base_name = strategy.replace('.exe', '')
            
            # Determine executable path
            # Check solvers directory first
            candidates = [
                self.solvers_dir / strategy,  # Original name (with .exe if present)
                self.solvers_dir / base_name,  # Without .exe
                self.bin_dir / strategy,       # Original name in bin/
                self.bin_dir / base_name,      # Without .exe in bin/
            ]
            
            exe_path = None
            for candidate in candidates:
                if candidate.exists() and candidate.is_file():
                    exe_path = candidate
                    break
            
            if exe_path is None:
                messagebox.showerror("Error", f"Strategy not found: {strategy}")
                self.log_status(f"✗ File not found: {strategy}")
                return

            # Prepare input payload from the current puzzle
            input_path = self.data_dir / "input.json"
            with open(input_path, "w", encoding="utf-8") as f:
                json.dump(self.current_puzzle, f, indent=2, ensure_ascii=False)
            input_payload = json.dumps(self.current_puzzle)

            self.log_status(f"Running strategy: {strategy}")
            self.terminal_text.delete("1.0", tk.END)
            self.append_terminal(f"$ type input.json | {strategy} > output.json")

            # Clear checker label (will be updated after solve)
            try:
                self.checker_label.config(text="")
            except Exception:
                pass

            # Record existing output.json mtime (if any) to detect if solver writes the file itself
            output_path = self.data_dir / "output.json"
            pre_mtime = output_path.stat().st_mtime if output_path.exists() else None

            self.set_running_state(True)
            self.start_timer()

            def run_and_finalize():
                try:
                    # Prepare Popen flags
                    popen_kwargs = {
                        'stdin': subprocess.PIPE,
                        'stdout': subprocess.PIPE,
                        'stderr': subprocess.PIPE,
                        'text': True,
                        'encoding': 'utf-8',
                        'cwd': str(self.data_dir),  # Run from data directory
                    }
                    if os.name == 'nt':
                        popen_kwargs['creationflags'] = subprocess.CREATE_NEW_PROCESS_GROUP

                    # Spawn process and communicate to get the full output
                    self.proc = subprocess.Popen([str(exe_path)], **popen_kwargs)
                    stdout_data, stderr_data = self.proc.communicate(input=input_payload)
                    rc = self.proc.returncode

                    # Display stderr in the terminal view
                    if stderr_data:
                        self.append_terminal("[err] " + stderr_data.strip())
                    
                    self.append_terminal(f"[exit] code {rc}")

                    if rc == 0:
                        self.log_status("✓ Strategy completed successfully")
                        
                        # Check if the solver wrote to output.json itself
                        post_mtime = output_path.stat().st_mtime if output_path.exists() else None
                        solver_wrote_file = (pre_mtime is None and post_mtime is not None) or \
                                          (pre_mtime is not None and post_mtime is not None and post_mtime > pre_mtime)
                        
                        if solver_wrote_file:
                            # Solver wrote to output.json directly
                            self.log_status("✓ Output saved by solver to output.json")
                            try:
                                with open(output_path, "r", encoding="utf-8") as f:
                                    content = f.read()
                                self.log_status(f"Preview: {content.strip()[:200]}...")
                            except Exception as e:
                                self.log_status(f"✗ Could not read output.json: {e}")
                            # Run checker to display Score and Rotations
                            try:
                                self.run_checker()
                            except Exception:
                                pass
                        elif stdout_data:
                            # Write the full, complete stdout to output.json
                            with open(output_path, "w", encoding="utf-8") as f:
                                f.write(stdout_data)
                            self.log_status("✓ Output saved to output.json (from solver stdout)")
                            self.log_status(f"Preview: {stdout_data.strip()[:200]}...")
                            # Run checker to display Score and Rotations
                            try:
                                self.run_checker()
                            except Exception:
                                pass
                        else:
                            self.log_status("✗ Solver produced no output (stdout is empty) and did not write output.json.")
                    else:
                        self.log_status(f"✗ Strategy failed with exit code {rc}")

                except FileNotFoundError:
                    messagebox.showerror("Error", f"Strategy not found: {strategy}")
                    self.log_status(f"✗ File not found: {strategy}")
                except Exception as e:
                    self.log_status(f"✗ An error occurred: {e}")
                finally:
                    self.stop_timer()
                    self.set_running_state(False)
                    self.proc = None

            # Run the solver in a separate thread
            threading.Thread(target=run_and_finalize, daemon=True).start()

        except Exception as e:
            messagebox.showerror("Error", f"Failed to start solver: {e}")
            self.log_status(f"✗ Error: {str(e)}")
    
    def save_puzzle_to_txt(self):
        """Save puzzle to input.txt format for exe files"""
        if not self.current_puzzle:
            return
        
        try:
            field = self.current_puzzle["problem"]["field"]
            size = field["size"]
            entities = field["entities"]
            
            input_txt_path = self.data_dir / "input.txt"
            with open(input_txt_path, "w") as f:
                f.write(f"{size}\n")
                for row in entities:
                    f.write(" ".join(map(str, row)) + "\n")
            
            self.log_status("✓ Puzzle saved to input.txt")
        except Exception as e:
            self.log_status(f"✗ Error saving to input.txt: {str(e)}")
    
    def submit_puzzle(self):
        """Submit solution to API (robust). Accepts any 2xx as success and replaces {id} in URL if present."""
        try:
            if not os.path.exists("output.json"):
                messagebox.showwarning("Warning", "output.json not found. Please solve puzzle first.")
                return
            
            with open("output.json", "r", encoding="utf-8") as f:
                output_data = json.load(f)
            
            raw_id = self.question_id.get().strip()
            # If the variable has full label like "61 - Q6", extract the numeric part
            if ' - ' in raw_id:
                raw_id = raw_id.split(' - ')[0].strip()
            if not raw_id:
                # Try to extract ID from combo box value (format: "id - name")
                combo_val = self.question_combo.get()
                if combo_val and ' - ' in combo_val:
                    raw_id = combo_val.split(' - ')[0].strip()
            
            if not raw_id:
                messagebox.showwarning("Warning", "Please select a Question ID")
                return
            
            enc_id = quote_plus(raw_id)
            base = self.post_api_url.get().strip()
            base_no_trail = base.rstrip('/')

            # Exact endpoint (no id in URL) per API spec
            url_candidates = [base_no_trail]

            # Build exact payload per API spec
            try:
                qid_int = int(raw_id)
            except Exception:
                qid_int = raw_id  # fallback as string if cannot cast
            payloads = [{
                "question_id": qid_int,
                "answer_data": output_data
            }]

            headers_base = {
                "Content-Type": "application/json", 
                "Accept": "application/json"
            }
            
            # Build header with Procon-Token
            token = self.authorization_token.get().strip()
            header_variants = []
            if token:
                header_variants.append({**headers_base, "Procon-Token": token})
            else:
                header_variants.append(headers_base)

            # Try combinations until one succeeds (2xx)
            last_status = None
            last_text = None
            success = False
            for u in url_candidates:
                for p in payloads:
                    for headers in header_variants:
                        try:
                            self.log_status(f"Submitting to: {u}")
                            self.log_status(f"Submission data: {str(p)[:300]}")
                            resp = requests.post(u, json=p, headers=headers, timeout=20, verify=self._get_requests_verify())
                        except Exception as re:
                            self.log_status(f"✗ Request error: {re}")
                            continue
                        last_status = resp.status_code
                        last_text = resp.text[:200]
                        if 200 <= resp.status_code < 300:
                            self.log_status(f"✓ Submission successful: {resp.status_code}")
                            messagebox.showinfo("Success", f"Submitted! HTTP {resp.status_code}")
                            success = True
                            break
                        else:
                            self.log_status(f"… got HTTP {resp.status_code}; response: {last_text}")
                    if success:
                        break
                if success:
                    break

            if not success:
                self.log_status(f"✗ Submission failed. Last status: {last_status}; body: {last_text}")
                messagebox.showerror("Error", f"Submission failed: {last_status}")
        except Exception as e:
            messagebox.showerror("Error", f"Error submitting puzzle: {str(e)}")
            self.log_status(f"✗ Error: {str(e)}")

if __name__ == "__main__":
    root = tk.Tk()
    app = PuzzleGUI(root)
    root.mainloop()

