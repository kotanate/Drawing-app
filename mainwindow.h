#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QToolBar>
#include <QListWidget>
#include <QComboBox>
#include "scribblearea.h"
#include <QDockWidget>
#include <QTextEdit>

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr);

private slots:
    void newCanvas();
    void open();
    void save();
    void penColor();
    void penWidth();
    void clear();
    void setFreehand();
    void setEraser();
    void setLine();
    void setRectangle();
    void setEllipse();
    void setFill();
    void setHandTool();
    void setZoomTool();
    void centerCanvas();
    void addFrame();
    void duplicateFrame();
    void deleteFrame();
    void onFrameClicked(QListWidgetItem *item);
    void playPause();
    void stop();
    void setFps(int fps);
    void exportFrames();
    void toggleNotes();
    void onNotesTextChanged();
    void onFrameChangedForNotes(int index);

private:
    void closeEvent(QCloseEvent *event) override;
    bool maybeSave();

    void showStartupDialog();
    void createActions();
    void createMenus();
    void createToolBars();
    void createTimeline();
    void updateTimeline();
    void updateFrameThumbnail(int index);
    void setEditingEnabled(bool enabled);

    ScribbleArea *scribbleArea = nullptr;
    QScrollArea *scrollArea = nullptr;

    QAction *newAct, *openAct, *saveAct, *colorAct, *widthAct, *clearAct,
        *undoAct, *redoAct, *freehandAct, *eraserAct, *lineAct,
        *rectAct, *ellipseAct, *fillAct, *handAct, *zoomAct, *centerAct,
        *playAct, *stopAct, *onionAct, *exportFramesAct;
    QSlider *penWidthSlider;
    QLabel *penWidthLabel;
    QPushButton *colorButton;
    QSlider *smoothingSlider;

    QToolBar *timelineToolBar;
    QListWidget *frameList;
    QComboBox *fpsCombo;

    QAction *notesAct;
    QDockWidget *notesDock;
    QTextEdit *notesEdit;
    bool updatingNotes = false;   // флаг для избежания рекурсии
};

#endif // MAINWINDOW_H