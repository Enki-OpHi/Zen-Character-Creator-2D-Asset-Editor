#include "LayoutEditor.h"

#include <QEvent>
#include <QFontMetrics>
#include <QGraphicsItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QShortcut>
#include <QStringList>
#include <QTimer>
#include <QWheelEvent>
#include <cmath>

namespace
{
	const double kMinZoom = 0.1;
	const double kMaxZoom = 16.0;
	const double kMinItemScale = 0.05;
	const double kMaxItemScale = 20.0;
	const int kPanStepPx = 40;
	const qreal kCanvasExtent = 20000; // half-size of the wide canvas that allows panning

	// Transparent layer over the viewport: draws the frame and the help text.
	// It is not part of the scene, so it does not appear in a render/export of the scene.
	class LayoutOverlay : public QWidget
	{
	public:
		explicit LayoutOverlay(QWidget* parent) : QWidget(parent)
		{
			setAttribute(Qt::WA_TransparentForMouseEvents);
			setAttribute(Qt::WA_NoSystemBackground);
			setFocusPolicy(Qt::NoFocus);
		}

		QPolygon frame;
		QString label;
		QString message;
		int zoomPercent = 100;
		bool unsaved = false;

	protected:
		void paintEvent(QPaintEvent*) override
		{
			QPainter p(this);
			p.setRenderHint(QPainter::Antialiasing);
			const QFontMetrics fm(p.font());

			if (!frame.isEmpty())
			{
				p.setPen(QPen(QColor(0, 170, 255), 2, Qt::DashLine));
				p.setBrush(Qt::NoBrush);
				p.drawPolygon(frame);

				if (!label.isEmpty())
				{
					const QRect box = frame.boundingRect();
					QRect tag = fm.boundingRect(label).adjusted(-6, -3, 6, 3);
					tag.moveTopLeft(QPoint(box.left(), qMax(0, box.top() - tag.height() - 4)));
					p.fillRect(tag, QColor(0, 0, 0, 190));
					p.setPen(Qt::white);
					p.drawText(tag, Qt::AlignCenter, label);
				}
			}

			QStringList hud;
			hud << (QString("EDIT MODE (F2: exit)   zoom ") + QString::number(zoomPercent) + "%"
					+ (unsaved ? "   [UNSAVED]" : ""))
				<< "Drag: move   |   Click + wheel: scale   |   Wheel: zoom"
				<< "Arrows / WASD: pan   |   Ctrl + arrows: fine move"
				<< "Tab: next   |   R: restore   |   0: view   |   Enter: save"
				<< "Ctrl+Z: undo   |   Ctrl+Y: redo";
			if (!message.isEmpty())
				hud << message;

			int w = 0;
			for (const QString& line : hud)
				w = qMax(w, fm.boundingRect(line).width());
			const int lineH = fm.height() + 2;
			const QRect hudBox(8, 8, w + 16, lineH * hud.size() + 10);
			p.fillRect(hudBox, QColor(0, 0, 0, 160));
			p.setPen(Qt::white);
			for (int i = 0; i < hud.size(); ++i)
				p.drawText(hudBox.left() + 8, hudBox.top() + 5 + lineH * (i + 1) - 4, hud.at(i));
		}
	};

	// QWheelEvent::pos() is deprecated since Qt 5.14; position() does not exist before that.
	inline QPoint wheelPos(const QWheelEvent* e)
	{
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
		return e->position().toPoint();
#else
		return e->pos();
#endif
	}

	inline LayoutOverlay* asOverlay(const QPointer<QWidget>& w)
	{
		return static_cast<LayoutOverlay*>(w.data());
	}
}

LayoutEditor::LayoutEditor(QGraphicsView* view)
	: QObject(view), view_(view)
{
	view_->installEventFilter(this);
	view_->viewport()->installEventFilter(this);

	// Zoom and pan are always available, so the view needs: no scroll bars (they would change the
	// size of the visible area), no automatic re-anchoring, a wide canvas to pan over, and keyboard focus on click.
	view_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	view_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	view_->setTransformationAnchor(QGraphicsView::NoAnchor);
	view_->setSceneRect(QRectF(-kCanvasExtent, -kCanvasExtent, 2 * kCanvasExtent, 2 * kCanvasExtent));
	if (view_->focusPolicy() == Qt::NoFocus)
		view_->setFocusPolicy(Qt::ClickFocus);
	QTimer::singleShot(0, this, [this]() { if (atHome_) resetView(); }); // show the default view once the window is laid out

	overlay_ = new LayoutOverlay(view_->viewport());
	overlay_->hide();

	// F2 turns edit mode on/off (the window that holds the view must be active).
	auto* toggleKey = new QShortcut(QKeySequence(Qt::Key_F2), view_);
	toggleKey->setContext(Qt::WindowShortcut);
	QObject::connect(toggleKey, &QShortcut::activated, this, [this]() { toggle(); });

	// The selection frame follows the canvas when it scrolls.
	QObject::connect(view_->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this](int) { updateOverlay(); });
	QObject::connect(view_->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) { updateOverlay(); });
}

void LayoutEditor::setActive(bool on)
{
	if (!view_ || on == active_)
		return;
	if (!on && canLeaveEditMode && !canLeaveEditMode())
		return; // the user chose to stay
	active_ = on;

	if (on)
	{
		// Pins the scene rectangle: without this it grows by itself when components are dragged far away
		// (which would change the size of the exported PNG and the centering of the default view).
		if (QGraphicsScene* sc = view_->scene())
			sc->setSceneRect(sc->sceneRect());

		view_->setFocus();
		overlay_->setGeometry(view_->viewport()->rect());
		overlay_->show();
		overlay_->raise();
		asOverlay(overlay_)->message.clear();
		updateOverlay();
	}
	else
	{
		endGesture(false);
		dragging_ = false;
		selected_ = nullptr;
		original_.clear();
		overlay_->hide();
		if (!panning_ && !spaceHeld_)
			view_->viewport()->unsetCursor();
		if (view_->scene())
			view_->scene()->setSceneRect(QRectF()); // the scene computes it by itself again
		// Zoom and position are NOT touched: navigation stays as the user left it.
	}

	if (onActiveChanged)
		onActiveChanged(on);
}

void LayoutEditor::showMessage(const QString& text, int milliseconds)
{
	if (!overlay_)
		return;
	asOverlay(overlay_)->message = text;
	overlay_->update();
	QTimer::singleShot(milliseconds, this, [this]()
	{
		if (overlay_)
		{
			asOverlay(overlay_)->message.clear();
			overlay_->update();
		}
	});
}

bool LayoutEditor::eventFilter(QObject* obj, QEvent* ev)
{
	if (!view_)
		return false;

	if (obj == view_->viewport())
	{
		switch (ev->type())
		{
		case QEvent::MouseButtonPress:    return onPress(static_cast<QMouseEvent*>(ev));
		case QEvent::MouseMove:           return onMove(static_cast<QMouseEvent*>(ev));
		case QEvent::MouseButtonRelease:  return onRelease(static_cast<QMouseEvent*>(ev));
		case QEvent::MouseButtonDblClick: return active_;
		case QEvent::Wheel:               return onWheel(static_cast<QWheelEvent*>(ev));
		case QEvent::Resize:
			overlay_->setGeometry(view_->viewport()->rect());
			updateOverlay();
			if (atHome_) // keep the default view centered while the window is resized
				QTimer::singleShot(0, this, [this]() { if (atHome_) resetView(); });
			return false;
		default: break;
		}
	}
	else if (obj == view_)
	{
		if (ev->type() == QEvent::KeyPress)
			return onKey(static_cast<QKeyEvent*>(ev));
		if (ev->type() == QEvent::KeyRelease)
		{
			QKeyEvent* k = static_cast<QKeyEvent*>(ev);
			if (k->key() == Qt::Key_Space && !k->isAutoRepeat())
			{
				spaceHeld_ = false;
				if (!panning_)
					view_->viewport()->unsetCursor();
				return true;
			}
		}
	}
	return false;
}

// ---------------------------------------------------------------- mouse

bool LayoutEditor::onPress(QMouseEvent* e)
{
	// Panning with the mouse is always available.
	if (e->button() == Qt::MiddleButton || (e->button() == Qt::LeftButton && spaceHeld_))
	{
		view_->setFocus();
		panning_ = true;
		panLast_ = e->pos();
		view_->viewport()->setCursor(Qt::ClosedHandCursor);
		return true;
	}

	if (!active_)
		return false; // everything below is edit mode only
	view_->setFocus();

	if (e->button() == Qt::LeftButton)
	{
		QGraphicsItem* hit = editableAt(e->pos());
		select(hit);
		if (hit)
		{
			dragging_ = true;
			dragStartScene_ = view_->mapToScene(e->pos());
			dragStartItemPos_ = hit->pos();
			gestureItem_ = hit;
			if (onGestureBegin)
				onGestureBegin(hit);
			view_->viewport()->setCursor(Qt::SizeAllCursor);
		}
		return true;
	}

	return false; // right click and others: normal behavior (context menu, etc.)
}

bool LayoutEditor::onMove(QMouseEvent* e)
{
	if (panning_)
	{
		const QPoint d = e->pos() - panLast_;
		panLast_ = e->pos();
		panBy(-d.x(), -d.y());
		return true;
	}

	if (dragging_)
	{
		QGraphicsItem* item = current();
		if (!item)
		{
			dragging_ = false;
			return true;
		}
		const QPointF now = view_->mapToScene(e->pos());
		const QPointF target = dragStartItemPos_ + (now - dragStartScene_);
		item->setPos(qRound(target.x()), qRound(target.y())); // integer positions: pos.zen2dpos uses integers
		notifyEdited();
		return true;
	}

	return false;
}

bool LayoutEditor::onRelease(QMouseEvent* e)
{
	if (panning_ && (e->button() == Qt::MiddleButton || e->button() == Qt::LeftButton))
	{
		panning_ = false;
		if (spaceHeld_)
			view_->viewport()->setCursor(Qt::OpenHandCursor);
		else
			view_->viewport()->unsetCursor();
		return true;
	}

	if (dragging_ && e->button() == Qt::LeftButton)
	{
		dragging_ = false;
		endGesture(false);
		view_->viewport()->unsetCursor();
		return true;
	}

	return false;
}

bool LayoutEditor::onWheel(QWheelEvent* e)
{
	const int dy = e->angleDelta().y();
	if (dy == 0)
		return true;
	const double notches = dy / 120.0;

	// Click-and-hold on a component + wheel: changes its size.
	if (dragging_ && current())
	{
		const double step = (e->modifiers() & Qt::ShiftModifier) ? 1.01 : 1.05;
		scaleSelected(std::pow(step, notches));
		return true;
	}

	// Wheel alone: canvas zoom, keeping the point under the cursor fixed.
	const double currentZoom = view_->transform().m11();
	double factor = std::pow(1.15, notches);
	const double target = qBound(kMinZoom, currentZoom * factor, kMaxZoom);
	factor = target / currentZoom;
	if (qFuzzyCompare(factor, 1.0))
		return true;

	const QPointF before = view_->mapToScene(wheelPos(e));
	view_->scale(factor, factor);
	const QPointF after = view_->mapToScene(wheelPos(e));
	const QPointF delta = after - before;
	view_->translate(delta.x(), delta.y());
	atHome_ = false;
	updateOverlay();
	return true;
}

// ---------------------------------------------------------------- keyboard

bool LayoutEditor::onKey(QKeyEvent* e)
{
	const bool ctrl = e->modifiers() & Qt::ControlModifier;
	const bool shift = e->modifiers() & Qt::ShiftModifier;

	// ---- Navigation: available outside edit mode too ----
	if (!ctrl)
	{
		const int step = shift ? kPanStepPx * 4 : kPanStepPx;
		switch (e->key())
		{
		case Qt::Key_Left:  case Qt::Key_A: panBy(-step, 0); return true;
		case Qt::Key_Right: case Qt::Key_D: panBy(step, 0);  return true;
		case Qt::Key_Up:    case Qt::Key_W: panBy(0, -step); return true;
		case Qt::Key_Down:  case Qt::Key_S: panBy(0, step);  return true;
		case Qt::Key_0:
		case Qt::Key_Home:
			resetView();
			return true;
		case Qt::Key_Space:
			if (!e->isAutoRepeat())
			{
				spaceHeld_ = true;
				if (!dragging_)
					view_->viewport()->setCursor(Qt::OpenHandCursor);
			}
			return true;
		default:
			break;
		}
	}

	if (!active_)
		return false; // everything below is edit mode only

	// ---- Edit mode ----
	if (ctrl && e->key() == Qt::Key_Z && !shift)
	{
		if (!dragging_ && onUndoRequested)
			onUndoRequested();
		return true;
	}
	if (ctrl && (e->key() == Qt::Key_Y || (e->key() == Qt::Key_Z && shift)))
	{
		if (!dragging_ && onRedoRequested)
			onRedoRequested();
		return true;
	}

	if (ctrl)
	{
		const int step = shift ? 10 : 1;
		switch (e->key())
		{
		case Qt::Key_Left:  nudgeSelected(-step, 0); return true;
		case Qt::Key_Right: nudgeSelected(step, 0);  return true;
		case Qt::Key_Up:    nudgeSelected(0, -step); return true;
		case Qt::Key_Down:  nudgeSelected(0, step);  return true;
		default: break;
		}
	}

	switch (e->key())
	{
	case Qt::Key_Tab:
		cycleSelection(true);
		return true;
	case Qt::Key_Backtab:
		cycleSelection(false);
		return true;
	case Qt::Key_R:
		restoreSelected();
		return true;
	case Qt::Key_Return:
	case Qt::Key_Enter:
		if (onSaveRequested)
			onSaveRequested();
		updateOverlay();
		return true;
	case Qt::Key_Escape:
		if (current())
			select(nullptr);
		else
			setActive(false);
		return true;
	default:
		break;
	}
	return false;
}

// ---------------------------------------------------------------- selection and editing

bool LayoutEditor::checkEditable(QGraphicsItem* item) const
{
	if (!item || item->parentItem())
		return false;
	if (isEditable)
		return isEditable(item);
	return dynamic_cast<QGraphicsPixmapItem*>(item) != nullptr;
}

QGraphicsItem* LayoutEditor::editableAt(const QPoint& viewPos) const
{
	// items() returns from top to bottom; transparent pixels do not count as "under the cursor".
	const QList<QGraphicsItem*> hits = view_->items(viewPos);
	for (QGraphicsItem* it : hits)
		if (checkEditable(it))
			return it;
	return nullptr;
}

QList<QGraphicsItem*> LayoutEditor::editableItems() const
{
	QList<QGraphicsItem*> result;
	if (!view_->scene())
		return result;
	const QList<QGraphicsItem*> all = view_->scene()->items(Qt::DescendingOrder);
	for (QGraphicsItem* it : all)
	{
		if (!it->isVisible())
			continue;
		const QRectF r = it->sceneBoundingRect();
		if (r.width() < 4 || r.height() < 4) // ignores 1x1 "none" assets
			continue;
		if (checkEditable(it))
			result.push_back(it);
	}
	return result;
}

QGraphicsItem* LayoutEditor::current()
{
	if (selected_ && (!view_->scene() || !view_->scene()->items().contains(selected_)))
		selected_ = nullptr;
	return selected_;
}

void LayoutEditor::select(QGraphicsItem* item)
{
	selected_ = item;
	if (item)
		remember(item);
	updateOverlay();
}

void LayoutEditor::remember(QGraphicsItem* item)
{
	if (original_.find(item) == original_.end())
	{
		OriginalState s;
		s.pos = item->pos();
		s.scale = item->scale();
		original_[item] = s;
	}
}

void LayoutEditor::cycleSelection(bool forward)
{
	const QList<QGraphicsItem*> items = editableItems();
	if (items.isEmpty())
		return;
	int index = items.indexOf(current());
	if (index < 0)
		index = forward ? -1 : 0;
	index = (index + (forward ? 1 : -1) + items.size()) % items.size();
	select(items.at(index));
}

void LayoutEditor::restoreSelected()
{
	QGraphicsItem* item = current();
	if (!item)
		return;
	const auto found = original_.find(item);
	if (found == original_.end())
		return;
	if (onGestureBegin)
		onGestureBegin(item);
	item->setPos(found->second.pos);
	item->setTransformOriginPoint(item->boundingRect().center());
	item->setScale(found->second.scale);
	notifyEdited();
	if (onGestureEnd)
		onGestureEnd(item, false);
}

void LayoutEditor::scaleSelected(double factor)
{
	QGraphicsItem* item = current();
	if (!item)
		return;
	const double s = qBound(kMinItemScale, item->scale() * factor, kMaxItemScale);
	item->setTransformOriginPoint(item->boundingRect().center()); // scale from the center
	item->setScale(s);
	notifyEdited();
}

void LayoutEditor::nudgeSelected(int dx, int dy)
{
	QGraphicsItem* item = current();
	if (!item)
		return;
	if (onGestureBegin)
		onGestureBegin(item);
	item->setPos(qRound(item->pos().x()) + dx, qRound(item->pos().y()) + dy);
	notifyEdited();
	if (onGestureEnd)
		onGestureEnd(item, true); // several presses in a row count as a single checkpoint
}

void LayoutEditor::panBy(int dx, int dy)
{
	QScrollBar* h = view_->horizontalScrollBar();
	QScrollBar* v = view_->verticalScrollBar();
	h->setValue(h->value() + dx);
	v->setValue(v->value() + dy);
	atHome_ = false;
	updateOverlay();
}

// Default view: no zoom, centered on the scene (how the program showed it before zoom/pan existed).
void LayoutEditor::resetView()
{
	view_->setTransform(QTransform());
	// Re-apply the wide canvas: it also refreshes the scroll ranges after a window resize.
	view_->setSceneRect(QRectF(-kCanvasExtent, -kCanvasExtent, 2 * kCanvasExtent, 2 * kCanvasExtent));
	if (view_->scene())
		view_->centerOn(view_->scene()->sceneRect().center());
	atHome_ = true;
	updateOverlay();
}

void LayoutEditor::endGesture(bool mergeable)
{
	if (!gestureItem_)
		return;
	QGraphicsItem* item = gestureItem_;
	gestureItem_ = nullptr;
	if (onGestureEnd)
		onGestureEnd(item, mergeable);
}

void LayoutEditor::notifyEdited()
{
	if (QGraphicsItem* item = current())
	{
		if (onItemEdited)
			onItemEdited(item);
	}
	updateOverlay();
}

void LayoutEditor::updateOverlay()
{
	if (!overlay_ || !view_ || !active_)
		return;

	LayoutOverlay* ov = asOverlay(overlay_);
	ov->frame = QPolygon();
	ov->label.clear();

	if (QGraphicsItem* item = current())
	{
		ov->frame = view_->mapFromScene(item->sceneBoundingRect());
		if (labelFor)
			ov->label = labelFor(item);
		if (ov->label.isEmpty())
			ov->label = QString("x=%1  y=%2  scale %3%")
				.arg(qRound(item->pos().x()))
				.arg(qRound(item->pos().y()))
				.arg(qRound(item->scale() * 100));
	}
	ov->zoomPercent = qRound(view_->transform().m11() * 100);
	ov->unsaved = hasUnsavedChanges ? hasUnsavedChanges() : false;
	ov->update();
}
