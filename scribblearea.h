#ifndef SCRIBBLEAREA_H
#define SCRIBBLEAREA_H

#include <QWidget>
#include <QImage>
#include <QColor>
#include <QPoint>
#include <QQueue>
#include <QVector>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QBuffer>
#include <QFile>

class QScrollArea;

class ScribbleArea : public QWidget
{
    Q_OBJECT

public:
    enum Tool {
        Freehand,
        Eraser,
        Line,
        Rectangle,
        Ellipse,
        Fill,
        Hand,
        Zoom,
        Eyedropper
    };

    explicit ScribbleArea(QWidget *parent = nullptr);

    void setTool(Tool newTool);
    void setPenColor(const QColor &newColor);
    void setPenWidth(int newWidth);
    void setTabletEnabled(bool enabled);
    void setCanvasSize(const QSize &size);
    void setScrollArea(QScrollArea *area);
    void centerCanvas();

    QColor getPenColor() const { return penColor; }
    int getPenWidth() const { return penWidth; }
    QSize getCanvasSize() const { return currentImage().size(); }

    void clearImage();
    bool loadImage(const QString &fileName);

    // Кадры
    void addFrame();
    void duplicateFrame();
    void deleteFrame();
    void switchToFrame(int index);
    int frameCount() const { return frames.size(); }
    int currentFrameIndex() const { return currentFrameIdx; }
    const QImage& getFrameImage(int index) const { return frames[index]; }

    // Проигрывание
    bool isPlaying() const { return playing; }
    void setFps(int fps);

    // Луковая кожа
    void setOnionSkinEnabled(bool enabled);
    bool isOnionSkinEnabled() const { return onionSkinEnabled; }

    // Проект и экспорт
    bool saveProject(const QString &fileName);
    bool loadProject(const QString &fileName);
    QStringList exportFrames(const QString &directory, const QString &baseName = "frame", int startNumber = 0);
    void newProject(const QSize &size);

    // Пипетка
    void pickColor(const QColor &color);

    // Заметки
    void setFrameNote(int index, const QString &note);
    QString frameNote(int index) const;

    // Флаг изменений
    bool isModified() const { return modified; }
    void setModified(bool m) { modified = m; }

    // Настройки сглаживания и чувствительности
    void setSmoothingDistance(qreal distance);
    qreal smoothingDistance() const { return m_smoothingDistance; }
    void setPressureSmoothing(qreal factor);
    qreal pressureSmoothing() const { return m_pressureSmoothing; }
    void setPressureExponent(qreal exponent);
    qreal pressureExponent() const { return m_pressureExponent; }

signals:
    void frameChanged(int currentIndex, int totalFrames);
    void framesModified();
    void frameContentModified(int frameIndex);
    void penColorChanged(const QColor &color);
    void frameNotesChanged(int index);

public slots:
    void undo();
    void redo();
    void playPause();
    void stop();

private slots:
    void nextFrame();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    bool event(QEvent *event) override;
    QSize sizeHint() const override;

private:
    void init(const QSize &size);
    void drawSoftLineTo(const QPoint &endPoint);
    void drawStroke(const QPointF &point, qreal pressure);
    void drawShape(const QPoint &endPoint);
    void tabletEvent(QTabletEvent *event);
    void resizeImage(QImage *image, const QSize &newSize);
    void floodFill(const QPoint &pos);
    void saveUndoState();
    void applyZoom(double factor, QPointF mousePos);
    QPoint widgetToImage(const QPointF &pos) const;
    QPointF widgetToImageF(const QPointF &pos) const;
    void updateHandCursor();
    QImage& currentImage();
    const QImage& currentImage() const;
    void loadFrameData();
    void emitFrameContentModified();
    void pickColorAt(const QPointF &pos);

    QVector<QImage> frames;
    int currentFrameIdx = 0;
    QImage currentFrameImage;

    QImage previewImage;
    bool scribbling = false;
    bool drawingShape = false;
    bool tabletEnabled = true;
    Tool tool = Freehand;
    QColor penColor = Qt::black;
    int penWidth = 3;
    QPoint lastPoint;
    QPoint startPoint;
    double currentPressure = 1.0;
    double tabletShapePressure = 0.0;

    double zoomFactor = 1.0;
    QScrollArea *scrollArea = nullptr;

    QPoint handPressGlobalPos;
    int handScrollX = 0;
    int handScrollY = 0;
    bool handMovingTemp = false;

    int margin = 2000;

    QQueue<QImage> undoStack;
    QQueue<QImage> redoStack;

    QTimer playTimer;
    bool playing = false;
    int fps = 12;

    bool onionSkinEnabled = false;

    // Пипетка
    Tool previousTool = Freehand;
    bool eyedropperActive = false;

    // Позиционное сглаживание
    QPointF m_smoothLastPoint;
    bool m_smoothInitialized = false;
    qreal m_smoothingDistance = 30.0;

    // Сглаживание давления и кривая чувствительности
    qreal m_smoothPressure = 0.0;
    qreal m_pressureSmoothing = 0.4;
    qreal m_pressureExponent = 1.0;

    // Заметки
    QVector<QString> frameNotes;

    // Флаг изменений
    bool modified = false;
};

#endif // SCRIBBLEAREA_H