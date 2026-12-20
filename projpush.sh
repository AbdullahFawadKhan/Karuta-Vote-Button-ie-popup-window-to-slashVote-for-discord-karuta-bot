#!/bin/bash

# ================= CONFIGURATION =================
GITHUB_USERNAME="AbdullahFawadKhan"
GITHUB_EMAIL="ricardopazzaz@gmail.com"
REPO_URL="https://github.com/AbdullahFawadKhan/ADBMS-theory-project-2024038-sem5-2024038"
BACKDATE="2026-12-20T14:30:00"
# =================================================

# 1. Link commit identity to your GitHub account
git config user.name "$GITHUB_USERNAME"
git config user.email "$GITHUB_EMAIL"

# 2. Initialize repo if not already initialized
if [ ! -d ".git" ]; then
    git init
    git branch -M main
fi

# 3. Stage all files
git add .

# 4. Commit with the custom past date (or amend if already committed)
export GIT_AUTHOR_DATE="$BACKDATE"
export GIT_COMMITTER_DATE="$BACKDATE"

if git rev-parse --verify HEAD >/dev/null 2>&1; then
    git commit --amend --no-edit --date="$BACKDATE"
else
    git commit -m "Initial commit"
fi

# 5. Connect to your GitHub repository and push
git remote remove origin 2>/dev/null
git remote add origin "$REPO_URL"
git push -u origin main --force

echo "Done! Project pushed with date: $BACKDATE"
