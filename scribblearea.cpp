#include "scribblearea.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QTabletEvent>
#include <QKeyEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QQueue>
#include <QtMath>

ScribbleArea::ScribbleArea(QWidget *parent)
    : QWidget(parent)
{
    init(QSize(900, 700));
    connect(&playTimer, &QTimer::timeout, this, &ScribbleArea::nextFrame);
}

void ScribbleArea::init(const QSize &size)
{
    setAttribute(Qt::WA_StaticContents, false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(120, 120, 120));
    setPalette(pal);

    frames.append(QImage(size, QImage::Format_ARGB32));
    frames[0].fill(Qt::transparent);
    currentFrameIdx = 0;
    loadFrameData();
    saveUndoState();
    modified = false;
    resize(size * zoomFactor + QSize(2 * margin, 2 * margin));

    frameNotes.append(QString());
}

void ScribbleArea::setScrollArea(QScrollArea *area) { scrollArea = area; }

// ---------- инструменты ----------
void ScribbleArea::setTool(Tool newTool)
{
    tool = newTool;
    scribbling = false;
    drawingShape = false;
    handMovingTemp = false;
    updateHandCursor();
}
void ScribbleArea::updateHandCursor()
{
    if (tool == Hand) setCursor(Qt::OpenHandCursor);
    else if (tool == Zoom) setCursor(Qt::CrossCursor);
    else setCursor(Qt::ArrowCursor);
}
void ScribbleArea::setPenColor(const QColor &c) { penColor = c; }
void ScribbleArea::setPenWidth(int w) { penWidth = qMax(1, w); }
void ScribbleArea::setTabletEnabled(bool enabled) { tabletEnabled = enabled; }

void ScribbleArea::setCanvasSize(const QSize &size)
{
    modified = true;
    for (int i = 0; i < frames.size(); ++i) {
        QImage newFrame(size, QImage::Format_ARGB32);
        newFrame.fill(Qt::transparent);
        QPainter p(&newFrame);
        p.drawImage(QPoint(0,0), frames[i]);
        frames[i] = newFrame;
    }
    loadFrameData();
    undoStack.clear();
    redoStack.clear();
    saveUndoState();
    resize(size * zoomFactor + QSize(2 * margin, 2 * margin));
    update();
}

// ---------- кадры ----------
void ScribbleArea::addFrame()
{
    modified = true;
    frames[currentFrameIdx] = currentFrameImage;
    QImage newFrame(currentFrameImage.size(), QImage::Format_ARGB32);
    newFrame.fill(Qt::transparent);
    frames.insert(currentFrameIdx + 1, newFrame);
    currentFrameIdx++;
    loadFrameData();
    emit framesModified();
    frameNotes.insert(currentFrameIdx, QString());
}
void ScribbleArea::duplicateFrame()
{
    modified = true;
    frames[currentFrameIdx] = currentFrameImage;
    frames.insert(currentFrameIdx + 1, currentFrameImage.copy());
    currentFrameIdx++;
    loadFrameData();
    emit framesModified();
    frameNotes.insert(currentFrameIdx, frameNotes[currentFrameIdx - 1]);
}
void ScribbleArea::deleteFrame()
{
    modified = true;
    if (frames.size() <= 1) return;
    frames.remove(currentFrameIdx);
    if (currentFrameIdx >= frames.size()) currentFrameIdx = frames.size() - 1;
    loadFrameData();
    emit framesModified();
    frameNotes.remove(currentFrameIdx);
}
void ScribbleArea::switchToFrame(int index)
{
    if (index < 0 || index >= frames.size()) return;
    modified = true;
    frames[currentFrameIdx] = currentFrameImage;
    currentFrameIdx = index;
    loadFrameData();
    emit frameChanged(currentFrameIdx, frames.size());
}
QImage& ScribbleArea::currentImage() { return currentFrameImage; }
const QImage& ScribbleArea::currentImage() const { return currentFrameImage; }
void ScribbleArea::loadFrameData()
{
    currentFrameImage = frames[currentFrameIdx].copy();
    undoStack.clear();
    redoStack.clear();
    saveUndoState();
    update();
}

// ---------- проигрывание ----------
void ScribbleArea::playPause()
{
    if (playing) {
        stop();
    } else {
        playing = true;
        playTimer.start(1000 / fps);
    }
}
void ScribbleArea::stop()
{
    if (playing) {
        playing = false;
        playTimer.stop();
    }
}
void ScribbleArea::nextFrame()
{
    int nextIdx = (currentFrameIdx + 1) % frames.size();
    switchToFrame(nextIdx);
}
void ScribbleArea::setFps(int newFps)
{
    fps = qMax(1, newFps);
    if (playing) playTimer.start(1000 / fps);
}

// ---------- луковая кожа ----------
void ScribbleArea::setOnionSkinEnabled(bool enabled)
{
    onionSkinEnabled = enabled;
    update();
}

// ---------- история ----------
void ScribbleArea::saveUndoState()
{
    undoStack.append(currentFrameImage.copy());
    if (undoStack.size() > 30) undoStack.removeFirst();
    redoStack.clear();
}
void ScribbleArea::undo()
{
    if (undoStack.size() <= 1) return;
    redoStack.append(currentFrameImage.copy());
    currentFrameImage = undoStack.takeLast();
    emitFrameContentModified();
    update();
}
void ScribbleArea::redo()
{
    if (redoStack.isEmpty()) return;
    undoStack.append(currentFrameImage.copy());
    currentFrameImage = redoStack.takeLast();
    emitFrameContentModified();
    update();
}
void ScribbleArea::clearImage()
{
    saveUndoState();
    currentFrameImage.fill(Qt::transparent);
    emitFrameContentModified();
    update();
}
void ScribbleArea::emitFrameContentModified()
{
    modified = true;
    emit frameContentModified(currentFrameIdx);
}

// ---------- координаты ----------
QSize ScribbleArea::sizeHint() const { return currentImage().size() * zoomFactor + QSize(2*margin,2*margin); }
QPoint ScribbleArea::widgetToImage(const QPointF &pos) const
{
    return QPoint(qFloor((pos.x()-margin)/zoomFactor), qFloor((pos.y()-margin)/zoomFactor));
}
QPointF ScribbleArea::widgetToImageF(const QPointF &pos) const
{
    return QPointF((pos.x() - margin) / zoomFactor,
                   (pos.y() - margin) / zoomFactor);
}
void ScribbleArea::centerCanvas()
{
    if (!scrollArea) return;

    zoomFactor = 1.0;
    resize(currentImage().size() * zoomFactor + QSize(2 * margin, 2 * margin));

    QSize viewportSize = scrollArea->viewport()->size();
    int imgW = currentImage().width() * zoomFactor;
    int imgH = currentImage().height() * zoomFactor;

    int targetX = margin - (viewportSize.width() - imgW) / 2;
    int targetY = margin - (viewportSize.height() - imgH) / 2;

    scrollArea->horizontalScrollBar()->setValue(targetX);
    scrollArea->verticalScrollBar()->setValue(targetY);

    update();
}

// ---------- зум ----------
void ScribbleArea::applyZoom(double factor, QPointF mousePos)
{
    if (!scrollArea) return;
    int oldSX = scrollArea->horizontalScrollBar()->value();
    int oldSY = scrollArea->verticalScrollBar()->value();
    QPointF vpPos = mousePos - QPointF(oldSX, oldSY);
    QPointF imgPt = widgetToImage(mousePos);
    zoomFactor *= factor;
    zoomFactor = qBound(0.1, zoomFactor, 10.0);
    resize(currentImage().size()*zoomFactor + QSize(2*margin,2*margin));
    QPointF newWPos(imgPt.x()*zoomFactor + margin, imgPt.y()*zoomFactor + margin);
    scrollArea->horizontalScrollBar()->setValue(qRound(newWPos.x() - vpPos.x()));
    scrollArea->verticalScrollBar()->setValue(qRound(newWPos.y() - vpPos.y()));
    update();
}

// ==================== МЫШЬ ====================
void ScribbleArea::mousePressEvent(QMouseEvent *event)
{
    if (playing) return;

    if (event->modifiers() & Qt::AltModifier && event->button() == Qt::LeftButton) {
        if (!eyedropperActive) {
            previousTool = tool;
            setCursor(Qt::CrossCursor);
            eyedropperActive = true;
        }
        pickColorAt(event->pos());
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) {
        if (tool == Hand) {
            if (scrollArea) {
                handPressGlobalPos = event->globalPosition().toPoint();
                handScrollX = scrollArea->horizontalScrollBar()->value();
                handScrollY = scrollArea->verticalScrollBar()->value();
                setCursor(Qt::ClosedHandCursor);
            }
            return;
        }
        if (tool == Zoom) {
            double step = (event->modifiers() & Qt::ControlModifier) ? 0.8 : 1.25;
            applyZoom(step, event->pos());
            return;
        }
        if (tool == Freehand || tool == Eraser) {
            saveUndoState();
            lastPoint = widgetToImage(event->pos());
            m_smoothInitialized = false;
            m_smoothPressure = 1.0;   // мышь даёт постоянное давление
            scribbling = true;
        } else if (tool == Line || tool == Rectangle || tool == Ellipse) {
            saveUndoState();
            startPoint = widgetToImage(event->pos());
            drawingShape = true;
        } else if (tool == Fill) {
            saveUndoState();
            floodFill(widgetToImage(event->pos()));
            emitFrameContentModified();
        }
    } else if (event->button() == Qt::MiddleButton) {
        if (scrollArea) {
            handPressGlobalPos = event->globalPosition().toPoint();
            handScrollX = scrollArea->horizontalScrollBar()->value();
            handScrollY = scrollArea->verticalScrollBar()->value();
            handMovingTemp = true;
            setCursor(Qt::ClosedHandCursor);
        }
    }
}
void ScribbleArea::mouseMoveEvent(QMouseEvent *event)
{
    if (playing) return;
    if ((tool == Hand && (event->buttons() & Qt::LeftButton)) || handMovingTemp) {
        if (scrollArea) {
            QPoint delta = event->globalPosition().toPoint() - handPressGlobalPos;
            scrollArea->horizontalScrollBar()->setValue(handScrollX - delta.x());
            scrollArea->verticalScrollBar()->setValue(handScrollY - delta.y());
        }
        return;
    }
    if (scribbling && (event->buttons() & Qt::LeftButton)) {
        drawStroke(widgetToImageF(event->pos()), 1.0);
    } else if (drawingShape) {
        drawShape(widgetToImage(event->pos()));
    }
}
void ScribbleArea::mouseReleaseEvent(QMouseEvent *event)
{
    if (playing) return;
    if (event->button() == Qt::LeftButton) {
        if (tool == Hand) { setCursor(Qt::OpenHandCursor); return; }
        if (tool == Zoom) return;

        if (scribbling) {
            scribbling = false;
            emitFrameContentModified();
        } else if (drawingShape) {
            QPoint endPt = widgetToImage(event->pos());
            QPainter painter(&currentFrameImage);
            painter.setPen(QPen(penColor, penWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (tool == Line) painter.drawLine(startPoint, endPt);
            else if (tool == Rectangle) painter.drawRect(QRect(startPoint, endPt));
            else if (tool == Ellipse) painter.drawEllipse(QRect(startPoint, endPt));
            drawingShape = false;
            emitFrameContentModified();
            update();
        }
    } else if (event->button() == Qt::MiddleButton) {
        if (handMovingTemp) { handMovingTemp = false; updateHandCursor(); }
    }
}

// ---------- колесо ----------
void ScribbleArea::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        double angleDelta = event->angleDelta().y();
        double factor = qPow(1.0015, angleDelta);
        applyZoom(factor, event->position());
        event->accept();
    } else QWidget::wheelEvent(event);
}

// ---------- рисование ----------
void ScribbleArea::drawSoftLineTo(const QPoint &endPoint)
{
    QPainter painter(&currentFrameImage);
    painter.setRenderHint(QPainter::Antialiasing, true);

    int radius = penWidth / 2;
    if (radius < 1) radius = 1;

    if (tool == Eraser) {
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::black);
    } else {
        painter.setPen(Qt::NoPen);
    }

    qreal dx = endPoint.x() - lastPoint.x();
    qreal dy = endPoint.y() - lastPoint.y();
    qreal dist = qSqrt(dx * dx + dy * dy);
    int steps = qMax(1, qFloor(dist / (radius * 0.1)));

    for (int i = 0; i <= steps; ++i) {
        qreal t = (steps == 0) ? 0.0 : (qreal)i / steps;
        QPointF pt(lastPoint.x() + dx * t, lastPoint.y() + dy * t);

        if (tool == Eraser) {
            painter.drawEllipse(pt, radius, radius);
        } else {
            QRadialGradient gradient(pt, radius);
            QColor centerColor = penColor;
            centerColor.setAlpha(255);
            QColor edgeColor = penColor;
            edgeColor.setAlpha(0);
            gradient.setColorAt(0.0, centerColor);
            gradient.setColorAt(1.0, edgeColor);
            painter.setBrush(gradient);
            painter.drawEllipse(pt, radius, radius);
        }
    }
    lastPoint = endPoint;
    update();
}

// ---------- drawStroke со сглаживанием позиции и давления ----------
void ScribbleArea::drawStroke(const QPointF &point, qreal pressure)
{
    // --- Сглаживание давления ---
    if (m_pressureSmoothing > 0.0) {
        m_smoothPressure += (pressure - m_smoothPressure) * m_pressureSmoothing;
    } else {
        m_smoothPressure = pressure;
    }
    qreal filteredPressure = qBound(0.0, m_smoothPressure, 1.0);
    qreal shapedPressure = qPow(filteredPressure, m_pressureExponent);

    // --- Позиционное сглаживание ---
    QPointF drawPoint = point;
    if (m_smoothingDistance > 0.0) {
        if (!m_smoothInitialized) {
            m_smoothLastPoint = point;
            m_smoothInitialized = true;
            drawPoint = point;
        } else {
            qreal dx = point.x() - m_smoothLastPoint.x();
            qreal dy = point.y() - m_smoothLastPoint.y();
            qreal dist = qSqrt(dx*dx + dy*dy);
            qreal alpha = qMin(1.0, dist / m_smoothingDistance);
            drawPoint = QPointF(
                m_smoothLastPoint.x() + dx * alpha,
                m_smoothLastPoint.y() + dy * alpha
                );
            m_smoothLastPoint = drawPoint;
        }
    }

    int dynamicWidth = qMax(1, static_cast<int>(penWidth * shapedPressure));
    int savedPenWidth = penWidth;
    penWidth = dynamicWidth;

    drawSoftLineTo(QPoint(qRound(drawPoint.x()), qRound(drawPoint.y())));

    penWidth = savedPenWidth;
}

void ScribbleArea::drawShape(const QPoint &endPoint)
{
    previewImage = currentFrameImage;
    QPainter painter(&previewImage);
    painter.setOpacity(0.5);
    painter.setPen(QPen(penColor, penWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (tool == Line) painter.drawLine(startPoint, endPoint);
    else if (tool == Rectangle) painter.drawRect(QRect(startPoint, endPoint));
    else if (tool == Ellipse) painter.drawEllipse(QRect(startPoint, endPoint));
    update();
}
void ScribbleArea::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // клетчатый фон
    painter.save();
    painter.translate(margin, margin);
    painter.scale(zoomFactor, zoomFactor);
    int cellSize = 20;
    QImage& img = drawingShape ? previewImage : currentFrameImage;
    for (int y = 0; y < img.height(); y += cellSize) {
        for (int x = 0; x < img.width(); x += cellSize) {
            bool light = ((x / cellSize) + (y / cellSize)) % 2 == 0;
            QColor col = light ? QColor(180,180,180) : QColor(140,140,140);
            painter.fillRect(x, y, cellSize, cellSize, col);
        }
    }
    painter.restore();

    // луковая кожа
    if (onionSkinEnabled && !playing && frames.size() > 1) {
        if (currentFrameIdx > 0) {
            const QImage &prev = frames[currentFrameIdx - 1];
            QImage blueTinted = prev;
            for (int y = 0; y < blueTinted.height(); ++y) {
                for (int x = 0; x < blueTinted.width(); ++x) {
                    QColor pixel = blueTinted.pixelColor(x, y);
                    if (pixel.alpha() > 0) {
                        pixel.setBlue(qMin(255, pixel.blue() + 100));
                        pixel.setRed(qMax(0, pixel.red() - 100));
                        pixel.setGreen(qMax(0, pixel.green() - 100));
                        blueTinted.setPixelColor(x, y, pixel);
                    }
                }
            }
            painter.save();
            painter.translate(margin, margin);
            painter.scale(zoomFactor, zoomFactor);
            painter.setOpacity(0.3);
            painter.drawImage(0, 0, blueTinted);
            painter.restore();
        }
        if (currentFrameIdx < frames.size() - 1) {
            const QImage &next = frames[currentFrameIdx + 1];
            QImage redTinted = next;
            for (int y = 0; y < redTinted.height(); ++y) {
                for (int x = 0; x < redTinted.width(); ++x) {
                    QColor pixel = redTinted.pixelColor(x, y);
                    if (pixel.alpha() > 0) {
                        pixel.setRed(qMin(255, pixel.red() + 100));
                        pixel.setGreen(qMax(0, pixel.green() - 100));
                        pixel.setBlue(qMax(0, pixel.blue() - 100));
                        redTinted.setPixelColor(x, y, pixel);
                    }
                }
            }
            painter.save();
            painter.translate(margin, margin);
            painter.scale(zoomFactor, zoomFactor);
            painter.setOpacity(0.3);
            painter.drawImage(0, 0, redTinted);
            painter.restore();
        }
    }

    // текущий кадр
    painter.save();
    painter.translate(margin, margin);
    painter.scale(zoomFactor, zoomFactor);
    if (drawingShape) painter.drawImage(0,0, previewImage);
    else painter.drawImage(0,0, currentFrameImage);
    painter.restore();
}
void ScribbleArea::resizeEvent(QResizeEvent *event) { QWidget::resizeEvent(event); }

// ---------- планшет ----------
bool ScribbleArea::event(QEvent *event)
{
    if (event->type() == QEvent::KeyRelease) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Alt && eyedropperActive) {
            tool = previousTool;
            eyedropperActive = false;
            updateHandCursor();
            return true;
        }
    }
    if (event->type() == QEvent::TabletPress ||
        event->type() == QEvent::TabletMove ||
        event->type() == QEvent::TabletRelease) {
        tabletEvent(static_cast<QTabletEvent*>(event));
        return true;
    }
    return QWidget::event(event);
}

void ScribbleArea::pickColorAt(const QPointF &pos)
{
    QPoint imgPt = widgetToImage(pos);
    if (!currentFrameImage.rect().contains(imgPt)) return;

    QColor color = currentFrameImage.pixelColor(imgPt);
    if (!color.isValid()) color = Qt::transparent;

    if (color.alpha() == 0) {
        setTool(Eraser);
        eyedropperActive = false;
        updateHandCursor();
        pickColor(color);
        return;
    }

    pickColor(color);
}

void ScribbleArea::tabletEvent(QTabletEvent *event)
{
    if (!tabletEnabled) return;
    if (tool == Hand || tool == Zoom) return;

    switch (event->type()) {
    case QEvent::TabletPress:
        if (event->modifiers() & Qt::AltModifier && event->button() == Qt::LeftButton) {
            if (!eyedropperActive) {
                previousTool = tool;
                setCursor(Qt::CrossCursor);
                eyedropperActive = true;
            }
            pickColorAt(event->position());
            event->accept();
            break;
        }
        if (event->button() == Qt::LeftButton) {
            if (tool == Freehand || tool == Eraser) {
                scribbling = true; drawingShape = false;
                saveUndoState();
                lastPoint = widgetToImage(event->position());
                m_smoothInitialized = false;
                m_smoothPressure = event->pressure();
                currentPressure = event->pressure();
            } else if (tool == Line || tool == Rectangle || tool == Ellipse) {
                scribbling = false; drawingShape = true;
                saveUndoState();
                startPoint = widgetToImage(event->position());
                m_smoothPressure = event->pressure();
                tabletShapePressure = m_smoothPressure;
            } else if (tool == Fill) {
                scribbling = false; drawingShape = false;
                saveUndoState();
                floodFill(widgetToImage(event->position()));
                emitFrameContentModified();
            }
        }
        event->accept();
        break;

    case QEvent::TabletMove:
        if (scribbling) {
            drawStroke(widgetToImageF(event->position()), event->pressure());
            update();
        } else if (drawingShape) {
            if (m_pressureSmoothing > 0.0) {
                m_smoothPressure += (event->pressure() - m_smoothPressure) * m_pressureSmoothing;
            } else {
                m_smoothPressure = event->pressure();
            }
            qreal filteredPressure = qBound(0.0, m_smoothPressure, 1.0);
            if (filteredPressure > tabletShapePressure)
                tabletShapePressure = filteredPressure;

            qreal shapedPressure = qPow(filteredPressure, m_pressureExponent);
            int dynamicWidth = qMax(1, static_cast<int>(penWidth * shapedPressure));

            QPoint imgPt = widgetToImage(event->position());
            previewImage = currentFrameImage;
            QPainter painter(&previewImage);
            painter.setOpacity(0.5);
            painter.setPen(QPen(penColor, dynamicWidth,
                                Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (tool == Line) painter.drawLine(startPoint, imgPt);
            else if (tool == Rectangle) painter.drawRect(QRect(startPoint, imgPt));
            else if (tool == Ellipse) painter.drawEllipse(QRect(startPoint, imgPt));
            update();
        }
        event->accept();
        break;

    case QEvent::TabletRelease:
        if (scribbling) {
            scribbling = false;
            emitFrameContentModified();
        } else if (drawingShape) {
            QPoint imgPt = widgetToImage(event->position());
            int dynamicWidth = qMax(1, static_cast<int>(penWidth * qPow(tabletShapePressure, m_pressureExponent)));
            QPainter painter(&currentFrameImage);
            painter.setPen(QPen(penColor, dynamicWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (tool == Line) painter.drawLine(startPoint, imgPt);
            else if (tool == Rectangle) painter.drawRect(QRect(startPoint, imgPt));
            else if (tool == Ellipse) painter.drawEllipse(QRect(startPoint, imgPt));
            drawingShape = false;
            emitFrameContentModified();
            update();
        }
        event->accept();
        break;

    default: break;
    }
}

// ---------- утилиты ----------
void ScribbleArea::resizeImage(QImage *img, const QSize &newSize)
{
    if (img->size() == newSize) return;
    QImage n(newSize, QImage::Format_ARGB32); n.fill(Qt::transparent);
    QPainter p(&n); p.drawImage(QPoint(0,0), *img); *img = n;
}
void ScribbleArea::floodFill(const QPoint &pos)
{
    if (!currentFrameImage.rect().contains(pos)) return;
    QRgb tgt = currentFrameImage.pixel(pos);
    QRgb col = penColor.rgba();
    if (tgt == col) return;
    QQueue<QPoint> q; q.enqueue(pos);
    while (!q.isEmpty()) {
        QPoint p = q.dequeue();
        if (!currentFrameImage.rect().contains(p) || currentFrameImage.pixel(p) != tgt) continue;
        currentFrameImage.setPixel(p, col);
        q.enqueue(QPoint(p.x(), p.y()-1)); q.enqueue(QPoint(p.x(), p.y()+1));
        q.enqueue(QPoint(p.x()-1, p.y())); q.enqueue(QPoint(p.x()+1, p.y()));
    }
    update();
}
bool ScribbleArea::loadImage(const QString &fn)
{
    QImage img; if (!img.load(fn)) return false;
    if (img.format() != QImage::Format_ARGB32) img = img.convertToFormat(QImage::Format_ARGB32);
    QSize ns = img.size();
    if (currentFrameImage.size() != ns) setCanvasSize(ns);
    currentFrameImage = img;
    frames[currentFrameIdx] = currentFrameImage.copy();
    undoStack.clear(); redoStack.clear(); saveUndoState();
    update();
    modified = true;
    return true;
}

// ---------- проект ----------
bool ScribbleArea::saveProject(const QString &fileName)
{
    QJsonObject root;
    root["version"] = 1;
    root["canvasWidth"] = currentFrameImage.width();
    root["canvasHeight"] = currentFrameImage.height();
    root["fps"] = fps;
    root["currentFrame"] = currentFrameIdx;

    QJsonArray notesArray;
    for (const QString &note : frameNotes)
        notesArray.append(note);
    root["notes"] = notesArray;

    QJsonArray framesArray;
    for (int i = 0; i < frames.size(); ++i) {
        QByteArray ba;
        QBuffer buffer(&ba);
        buffer.open(QIODevice::WriteOnly);
        frames[i].save(&buffer, "PNG");
        QJsonObject frameObj;
        frameObj["image"] = QString::fromLatin1(ba.toBase64());
        framesArray.append(frameObj);
    }
    root["frames"] = framesArray;

    QJsonDocument doc(root);
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    qint64 written = file.write(doc.toJson());
    file.close();
    if (written != -1) {
        modified = false;
        return true;
    }
    return false;
}

bool ScribbleArea::loadProject(const QString &fileName)
{
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QByteArray data = file.readAll();
    file.close();

    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError)
        return false;

    QJsonObject root = doc.object();
    if (root["version"].toInt() != 1)
        return false;

    int newWidth = root["canvasWidth"].toInt();
    int newHeight = root["canvasHeight"].toInt();
    QSize newSize(newWidth, newHeight);

    frames.clear();
    QJsonArray framesArray = root["frames"].toArray();
    for (const QJsonValue &val : framesArray) {
        QJsonObject obj = val.toObject();
        QByteArray imgData = QByteArray::fromBase64(obj["image"].toString().toLatin1());
        QImage frame;
        if (!frame.loadFromData(imgData, "PNG")) return false;
        frames.append(frame);
    }
    if (frames.isEmpty()) return false;

    for (int i = 0; i < frames.size(); ++i) {
        if (frames[i].size() != newSize) {
            QImage resized(newSize, QImage::Format_ARGB32);
            resized.fill(Qt::transparent);
            QPainter p(&resized);
            p.drawImage(QPoint(0, 0), frames[i]);
            frames[i] = resized;
        }
    }

    QJsonArray notesArray = root["notes"].toArray();
    frameNotes.clear();
    for (const QJsonValue &val : notesArray)
        frameNotes.append(val.toString());
    while (frameNotes.size() < frames.size())
        frameNotes.append(QString());

    currentFrameIdx = root["currentFrame"].toInt(0);
    if (currentFrameIdx >= frames.size())
        currentFrameIdx = 0;
    fps = root["fps"].toInt(12);

    loadFrameData();
    undoStack.clear(); redoStack.clear(); saveUndoState();
    update();
    modified = false;
    emit framesModified();
    return true;
}

QStringList ScribbleArea::exportFrames(const QString &directory, const QString &baseName, int startNumber)
{
    QStringList savedFiles;
    int num = startNumber;
    for (int i = 0; i < frames.size(); ++i) {
        QString fileName = QString("%1/%2_%3.png")
        .arg(directory)
            .arg(baseName)
            .arg(num, 4, 10, QChar('0'));
        if (frames[i].save(fileName, "PNG")) {
            savedFiles.append(fileName);
            num++;
        }
    }
    return savedFiles;
}

void ScribbleArea::newProject(const QSize &size)
{
    frames.clear();
    QImage newFrame(size, QImage::Format_ARGB32);
    newFrame.fill(Qt::transparent);
    frames.append(newFrame);
    currentFrameIdx = 0;
    loadFrameData();
    undoStack.clear();
    redoStack.clear();
    saveUndoState();

    zoomFactor = 1.0;
    resize(size * zoomFactor + QSize(2 * margin, 2 * margin));
    if (scrollArea)
        centerCanvas();

    frameNotes.clear();
    frameNotes.append(QString());

    modified = false;
    emit framesModified();
    update();
}

void ScribbleArea::pickColor(const QColor &color)
{
    penColor = color;
    if (tool == Eraser && color.alpha() > 0) {
        setTool(Freehand);
    }
    emit penColorChanged(penColor);
}

void ScribbleArea::setFrameNote(int index, const QString &note)
{
    if (index < 0 || index >= frameNotes.size()) return;
    frameNotes[index] = note;
    emit frameNotesChanged(index);
}

QString ScribbleArea::frameNote(int index) const
{
    if (index < 0 || index >= frameNotes.size()) return QString();
    return frameNotes[index];
}

// ---------- настройки сглаживания ----------
void ScribbleArea::setSmoothingDistance(qreal distance)
{
    m_smoothingDistance = qMax(0.0, distance);
    m_smoothInitialized = false;
}

void ScribbleArea::setPressureSmoothing(qreal factor)
{
    m_pressureSmoothing = qBound(0.0, factor, 1.0);
    m_smoothPressure = 0.0;
}

void ScribbleArea::setPressureExponent(qreal exponent)
{
    m_pressureExponent = qMax(0.1, exponent);
}