#pragma once
// LayoutEditor - Paint-style canvas navigation and "layer editing" mode for a QGraphicsView.
//
// ALWAYS available (the keyboard needs the view to have focus: click on the character area once):
//   Wheel over the character area    zoom the canvas (towards the cursor)
//   Arrows / WASD                    pan the canvas (Shift = faster)
//   Middle button or Space + drag    pan the canvas with the mouse
//   0 / Home                         reset zoom and position to the default view
//
// Only in EDIT MODE (F2 turns it on / off):
//   Click + drag             move the component under the cursor
//   Click-and-hold + wheel   enlarge / shrink the component (Shift = fine step)
//   Ctrl + arrows            move the component 1 px at a time (Shift = 10 px)
//   Tab / Shift+Tab          select the next / previous component
//   R                        restore the component (position and size from this session)
//   Ctrl+Z                   undo the last gesture (every click-and-hold is a checkpoint)
//   Ctrl+Y / Ctrl+Shift+Z    redo (only if no new action was made after undoing)
//   Enter                    save (calls onSaveRequested)
//   Esc                      deselect; Esc again leaves edit mode
//
// The class does NOT know the program's data: it moves and scales the QGraphicsItems and
// notifies through callbacks (std::function) so GraphicsDisplay can update its own data.
// It does not use Q_OBJECT, so no moc is needed.

#include <QObject>
#include <QPointer>
#include <QPointF>
#include <QPoint>
#include <QString>
#include <QTransform>
#include <QList>
#include <QGraphicsView>
#include <functional>
#include <map>

class QGraphicsItem;
class QMouseEvent;
class QWheelEvent;
class QKeyEvent;
class QWidget;

class LayoutEditor : public QObject
{
public:
	// 'view' must be the QGraphicsView where the character is drawn.
	// The editor becomes a child of 'view' (Qt destroys it together with the view).
	explicit LayoutEditor(QGraphicsView* view);

	// --- callbacks (all optional) ---
	// Which items can be moved/scaled. Default: any QGraphicsPixmapItem.
	std::function<bool(QGraphicsItem*)> isEditable;
	// Text of the selection frame. By default it shows the scene position and scale.
	std::function<QString(QGraphicsItem*)> labelFor;
	// Called every time an item changes position or size.
	std::function<void(QGraphicsItem*)> onItemEdited;
	// Called when Enter is pressed.
	std::function<void()> onSaveRequested;
	// Called when entering / leaving edit mode.
	std::function<void(bool)> onActiveChanged;

	// --- history (undo / redo) ---
	// The editor only reports each "gesture" (click-and-hold, arrow-key nudge, restore);
	// whoever uses it stores the states and applies undo/redo.
	std::function<void(QGraphicsItem*)> onGestureBegin;         // right before an item changes
	std::function<void(QGraphicsItem*, bool)> onGestureEnd;     // right after; true = can be merged with the previous gesture (arrow keys)
	std::function<void()> onUndoRequested;                      // Ctrl+Z
	std::function<void()> onRedoRequested;                      // Ctrl+Y or Ctrl+Shift+Z
	// To show "UNSAVED" in the help overlay.
	std::function<bool()> hasUnsavedChanges;
	// Called before leaving edit mode (F2 / Esc). Return false to stay in edit mode
	// (for example when the user picks "Cancel" in an unsaved-changes prompt).
	std::function<bool()> canLeaveEditMode;

	// Selects an item (for example after an undo) / redraws the frame and the help overlay.
	void selectItem(QGraphicsItem* item) { select(item); }
	void refresh() { updateOverlay(); }

	bool isActive() const { return active_; }
	void setActive(bool on);
	void toggle() { setActive(!active_); }

	// Short on-screen message (for example "Saved").
	void showMessage(const QString& text, int milliseconds = 2500);

protected:
	bool eventFilter(QObject* obj, QEvent* ev) override;

private:
	struct OriginalState { QPointF pos; qreal scale; };

	bool onPress(QMouseEvent* e);
	bool onMove(QMouseEvent* e);
	bool onRelease(QMouseEvent* e);
	bool onWheel(QWheelEvent* e);
	bool onKey(QKeyEvent* e);

	bool checkEditable(QGraphicsItem* item) const;
	QGraphicsItem* editableAt(const QPoint& viewPos) const;
	QList<QGraphicsItem*> editableItems() const;
	QGraphicsItem* current();   // selected_ if it still exists in the scene
	void select(QGraphicsItem* item);
	void remember(QGraphicsItem* item);
	void cycleSelection(bool forward);
	void restoreSelected();
	void scaleSelected(double factor);
	void nudgeSelected(int dx, int dy);
	void panBy(int dx, int dy);
	void resetView();
	void notifyEdited();
	void endGesture(bool mergeable);
	void updateOverlay();

	QPointer<QGraphicsView> view_;
	QPointer<QWidget> overlay_;
	bool active_ = false;

	QGraphicsItem* selected_ = nullptr;
	QGraphicsItem* gestureItem_ = nullptr; // item of the gesture in progress (click-and-hold)
	std::map<QGraphicsItem*, OriginalState> original_;

	bool dragging_ = false;
	bool panning_ = false;
	bool spaceHeld_ = false;
	QPointF dragStartScene_;
	QPointF dragStartItemPos_;
	QPoint panLast_;

	// true while the view shows the default position/zoom (so it re-centers when the window is resized)
	bool atHome_ = true;
};
