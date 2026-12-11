[README.md](https://github.com/user-attachments/files/36214656/README.md)
# Advanced Snake Game in C++

## Project Overview
This project is an advanced console-based Snake Game developed in C++ as part of a Programming Fundamentals (PF) Lab project.
The game provides an interactive gaming experience with multiple difficulty levels, different game modes, obstacles, bonus fruits, and a high-score tracking system.

## Features
- **Multiple Difficulty Levels:** Easy, Medium, and Hard.
- **Two Game Modes:**
  - Classic Mode: The game ends when the snake hits a wall.
  - Wrapped Mode: The snake can pass through walls and appear on the opposite side.
- **Obstacle System:** Randomly generated obstacles based on difficulty.
- **Bonus Fruits:** Special bonus fruits appear after every five normal fruits.
- **Score System:** Earn 10 points for normal fruits and 30 points for bonus fruits.
- **High-Score System:** Saves the highest score and player's name in a file.
- **Pause and Resume:** Pause or continue the game anytime.
- **Console Graphics:** Colored snake, fruits, bonus items, and game borders.
- **Collision Detection:** Detects wall, obstacle, and self-collisions.
- **Random Fruit Generation:** Fruits appear at random valid positions.

## Technologies Used
- Programming Language: C++
- Compiler: MinGW / GCC (Windows)
- IDE: Visual Studio or Code::Blocks
- Libraries: iostream, vector, string, fstream, ctime, algorithm, windows.h, conio.h

## Game Controls

Key | Action 

 W  | Move Up 
 A  | Move Left 
 S  | Move Down 
 D  | Move Right 
 P  | Pause / Resume 
 X  | Quit Game 

## Difficulty Levels
- **Easy:** Slower snake speed with fewer obstacles.
- **Medium:** Moderate snake speed and obstacles.
- **Hard:** Faster snake speed with more obstacles.

## How to Run
1. Clone or download this repository.
2. Open the project in Visual Studio or Code::Blocks.
3. Open the `SnakeGame.cpp` file.
4. Compile and run the program.
5. Enter your player name and start playing.

**Note:** This project is designed for Windows because it uses Windows-specific libraries such as `windows.h` and `conio.h`. It requires a compatible Windows C++ compiler.

## Learning Outcomes
This project demonstrates the practical implementation of fundamental C++ programming concepts, including:
- Variables and data types
- Conditional statements and loops
- Functions and modular programming
- Structures and enumerations
- Vectors and dynamic arrays
- File handling
- Random number generation
- Basic game logic and collision detection

## Author
Developed as a Programming Fundamentals (PF) Lab Project.
