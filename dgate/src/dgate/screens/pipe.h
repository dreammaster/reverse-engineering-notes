/* The broken pipe: up to five pieces are carried with the mouse, turned and turned over (original: 0x56763 - 0x59160). */
#ifndef DGATE_SCREENS_PIPE_H
#define DGATE_SCREENS_PIPE_H

#include "dgate/region.h"
#include "dgate/screens/special.h"

namespace DGate {

class PipeScreen : public SpecialScreen {
public:
	explicit PipeScreen(MainScreen &main) : SpecialScreen(main) {}
	/** 1 = the pipe is whole now */
	int run();

private:
	/** Places are 19 x 16 pixels; those from (1, 1) to (14, 10) can be used. */
	enum { kPlaceWidth = 19, kPlaceHeight = 16, kColumns = 14, kRows = 10, kPieces = 5, kShapes = 14, kUndoMax = 256 };
	enum Action { kNoAction, kExit, kHelp, kUndo, kReset };

	/** What a piece looks like in one of its positions. */
	struct Shape {
		Picture picture;
		int baseX, baseY;                // where the picture is in the file: the frames of the animations are relative to it
		int columns, rows;
		byte cells[16];                  // 4 to a row: 0 = nothing there, or which sides are closed
		std::vector<Common::Point> corners;
		int flipFrames, flipCount, turnFrames, turnCount;      // -1 = none
	};
	struct Piece {
		int column = 0, row = 0;
		int position = 0;                // of 8: 4 turned by 90 degrees, and the same turned over
		int side = 0;                    // -1 = it is turned over, 0 and 2 = the same on both sides
		std::vector<int> shapes;         // of its positions
		bool there = false;
	};
	struct Change {
		int piece;
		Piece before;
	};

	bool readTables();
	void placeEnd(int picture, int x);
	void occupy(int column, int row, bool occupied);
	bool isOccupied(int column, int row) const;
	void occupyShape(const Piece &piece, bool occupied);
	void placeAll();

	const Shape &shape() const { return _shapes[_shape]; }
	void newShape(int which);
	/** The part of the screen with this button has changed. */
	void keepButton(int number);
	void enableUndo(bool enabled);
	void draw();

	void act(int action);
	void undo();
	void pickUp(int x, int y);
	/** False if it doesn't fit there. */
	bool place();
	/** True if the pipe is whole now. */
	bool putDown();
	void followMouse(int x, int y);
	void turn(bool left);
	void turnOver();
	void startAnimation(int firstFrame, int count, bool backwards);
	void animate();
	void beep();
	bool isWhole() const;

	Shape _shapes[kShapes];
	Piece _pieces[kPieces];
	bool _occupied[kRows][kColumns];
	Picture _base;                       // without the pieces
	std::vector<Change> _changes;

	// The piece that is being moved
	bool _moving = false;
	int _piece = 0, _shape = 0;
	int _x = 0, _y = 0, _width = 0, _height = 0;
	int _grabX = 0, _grabY = 0;          // where the pointer was on it

	// Its animation
	std::vector<Picture> _frames;        // relative to _x, _y; empty = none is running
	int _frame = 0, _lastFrame = 0, _step = 1, _originX = 0, _originY = 0, _oldShape = 0;
	bool _byFrames = false;              // the first and last frame say where the piece is, not the shapes
	uint32 _due = 0;
};

} // namespace DGate

#endif
