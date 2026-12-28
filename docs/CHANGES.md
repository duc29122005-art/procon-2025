# GUI Updates - Question Fetching & Authorization

## Changes Made

### 1. **API Configuration Updates**
- **GET API URL**: Changed to `https://procon25-api.haiuet.me/question`
- **POST API URL**: Changed to `https://procon25-api.haiuet.me/answer`
- **New Authorization Token Field**: Added password-masked input field for API authentication token

### 2. **Question Fetching by Match ID**
Instead of fetching a single question by ID, the GUI now:
- Accepts a **Match ID** (integer)
- Fetches ALL questions from the API endpoint
- **Filters questions by match_id** automatically
- Displays them in a dropdown list sorted by question ID
- Format: `{question_id} - {question_name}`

### 3. **New UI Components**

#### API Configuration Section:
```
Authorization Token: [password field] ← NEW
```

#### Puzzle Control Section:
```
Match ID: [input field]
[Get Questions Button] ← NEW (replaces "Get Puzzle")

Question ID: [dropdown] ← NEW (auto-populated after Get Questions)
[Load from File Button]
```

### 4. **New Methods**

#### `get_questions_by_match()`
- Fetches all questions from API endpoint
- Filters by the specified Match ID
- Populates the Question ID dropdown
- Automatically loads the first question
- Includes Authorization header if token is provided

#### `load_selected_question()`
- Triggered when a question is selected from dropdown
- Parses `question_data` JSON string
- Normalizes to internal puzzle format
- Saves to `input.json`
- Displays the puzzle grid

### 5. **Authorization Token Support**
- Added to both GET and POST requests
- Format: `Authorization: Bearer {token}`
- Optional - requests work without token if not provided
- Masked input field for security

### 6. **Updated Submit Logic**
- Now uses the selected **Question ID** instead of puzzle_id
- Extracts ID from dropdown selection if needed
- Includes Authorization header in POST request

## Usage Flow

1. **Enter Match ID** (e.g., "1")
2. **Click "Get Questions"** button
   - Fetches all questions for that match
   - Populates dropdown with question list
3. **Select a Question** from dropdown
   - Automatically loads and displays the puzzle
4. **Choose Strategy** and **Click "Solve"**
5. **Click "Submit (POST)"** to submit the solution
   - Uses the selected question ID
   - Includes Authorization token if provided

## Example Data Structure

### API Response (GET /question)
```json
{
  "count": 95,
  "data": [
    {
      "id": 1,
      "name": "Question 1",
      "question_data": "{\"field\":{\"size\":12,\"entities\":[[...]]}}",
      "match_id": 1,
      ...
    },
    ...
  ]
}
```

### Filtered Questions (Match ID = 1)
- Question 1, Question 2, Question 3, etc.
- All with `match_id: 1`

## Notes

- **Token**: Leave empty if API doesn't require authentication
- **Match ID**: Must be a valid integer from the API
- **Question Selection**: Dropdown auto-updates when "Get Questions" is clicked
- **File Format**: `input.json` is automatically saved with selected question data





