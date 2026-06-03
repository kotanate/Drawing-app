#include "mainwindow.h"
#include <QMenuBar>
#include <QToolBar>
#include <QAction>
#include <QColorDialog>
#include <QInputDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QApplication>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QDialog>
#include <QFormLayout>
#include <QComboBox>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QScrollArea>
#include <QTimer>
#include <QListWidget>
#include <QPainter>
#include <QCloseEvent>
#include <QDockWidget>
#include <QTextEdit>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    showStartupDialog();
    if (!scribbleArea) scribbleArea = new ScribbleArea(this);

    scrollArea = new QScrollArea(this);
    scrollArea->setWidget(scribbleArea);
    scrollArea->setWidgetResizable(false);
    scrollArea->setAlignment(Qt::AlignCenter);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    scrollArea->setStyleSheet("QScrollArea { background: transparent; }");
    scribbleArea->setScrollArea(scrollArea);

    createActions();
    createMenus();
    createToolBars();
    createTimeline();

    setCentralWidget(scrollArea);

    // ---------- Панель заметок ----------
    notesDock = new QDockWidget("Заметки кадра", this);
    notesDock->setAllowedAreas(Qt::RightDockWidgetArea);
    notesEdit = new QTextEdit;
    notesEdit->setPlaceholderText("Введите реплику или заметку...");
    notesDock->setWidget(notesEdit);
    addDockWidget(Qt::RightDockWidgetArea, notesDock);
    notesDock->hide();  // изначально скрыта

    connect(notesEdit, &QTextEdit::textChanged, this, &MainWindow::onNotesTextChanged);
    connect(scribbleArea, &ScribbleArea::frameChanged, this, &MainWindow::onFrameChangedForNotes);
    connect(scribbleArea, &ScribbleArea::frameNotesChanged, this, [this](int index) {
        if (index == scribbleArea->currentFrameIndex() && !updatingNotes) {
            updatingNotes = true;
            notesEdit->setPlainText(scribbleArea->frameNote(index));
            updatingNotes = false;
        }
    });
    // -----------------------------------

    setWindowTitle("Drawing App - Qt 6.10");
    resize(1000, 700);
    QTimer::singleShot(0, scribbleArea, &ScribbleArea::centerCanvas);

    // Подключение обновления цвета после пипетки
    connect(scribbleArea, &ScribbleArea::penColorChanged, this, [this](const QColor &c) {
        QPixmap pix(24, 24);
        QPainter p(&pix);
        // клетчатый фон для отображения прозрачности
        for (int y = 0; y < 24; y += 6) {
            for (int x = 0; x < 24; x += 6) {
                bool light = ((x / 6) + (y / 6)) % 2 == 0;
                p.fillRect(x, y, 6, 6, light ? QColor(180,180,180) : QColor(140,140,140));
            }
        }
        // рисуем выбранный цвет с учётом прозрачности
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.fillRect(0, 0, 24, 24, c);
        p.end();
        colorButton->setIcon(pix);
        colorButton->setIconSize(QSize(24, 24));
    });
}

// ==================== СТАРТОВЫЙ ДИАЛОГ ====================
void MainWindow::showStartupDialog()
{
    scribbleArea = new ScribbleArea(this);

    QDialog dlg(this);
    dlg.setWindowTitle("Размер изображения");
    dlg.setFixedSize(350, 280);

    QGroupBox *groupBox = new QGroupBox("Размер изображения", &dlg);
    groupBox->setGeometry(10, 10, 330, 220);

    QLabel *presetLabel = new QLabel("Предустановленный:", groupBox);
    presetLabel->setGeometry(10, 20, 150, 20);

    QComboBox *presetCombo = new QComboBox(groupBox);
    presetCombo->setGeometry(10, 40, 310, 25);
    presetCombo->addItem("800 × 600",       QSize(800, 600));
    presetCombo->addItem("1024 × 768",      QSize(1024, 768));
    presetCombo->addItem("1280 × 720",      QSize(1280, 720));
    presetCombo->addItem("A4 (книжная)",    QSize(595, 842));
    presetCombo->addItem("A4 (альбомная)",  QSize(842, 595));
    presetCombo->addItem("Свой размер",     QSize(0, 0));

    QLabel *widthLabel = new QLabel("Ширина:", groupBox);
    widthLabel->setGeometry(10, 75, 80, 20);
    QSpinBox *widthSpin = new QSpinBox(groupBox);
    widthSpin->setRange(1, 10000);
    widthSpin->setValue(800);
    widthSpin->setGeometry(100, 73, 100, 25);

    QLabel *pxLabelW = new QLabel("пикс.", groupBox);
    pxLabelW->setGeometry(205, 75, 40, 20);

    QLabel *heightLabel = new QLabel("Высота:", groupBox);
    heightLabel->setGeometry(10, 105, 80, 20);
    QSpinBox *heightSpin = new QSpinBox(groupBox);
    heightSpin->setRange(1, 10000);
    heightSpin->setValue(600);
    heightSpin->setGeometry(100, 103, 100, 25);

    QLabel *pxLabelH = new QLabel("пикс.", groupBox);
    pxLabelH->setGeometry(205, 105, 40, 20);

    QLabel *resLabel = new QLabel("Разрешение:", groupBox);
    resLabel->setGeometry(10, 135, 100, 20);
    QLineEdit *resValue = new QLineEdit("236,22", groupBox);
    resValue->setReadOnly(true);
    resValue->setGeometry(100, 133, 70, 22);
    QLabel *unitLabel = new QLabel("пикс/см", groupBox);
    unitLabel->setGeometry(175, 135, 50, 20);

    // Логика блокировки размеров при выборе пресета
    QObject::connect(presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     [&](int index) {
                         QSize size = presetCombo->itemData(index).toSize();
                         if (size.isValid() && size.width() > 0) {
                             widthSpin->setValue(size.width());
                             heightSpin->setValue(size.height());
                             widthSpin->setEnabled(false);
                             heightSpin->setEnabled(false);
                         } else {
                             widthSpin->setEnabled(true);
                             heightSpin->setEnabled(true);
                         }
                     });

    // Инициализация: ищем текущий размер в пресетах или включаем "Свой размер"
    QSize curSize = scribbleArea->getCanvasSize();
    bool found = false;
    for (int i = 0; i < presetCombo->count(); ++i) {
        if (presetCombo->itemData(i).toSize() == curSize) {
            presetCombo->setCurrentIndex(i);
            found = true;
            break;
        }
    }
    if (!found) {
        presetCombo->setCurrentIndex(presetCombo->count() - 1);
        widthSpin->setValue(curSize.width());
        heightSpin->setValue(curSize.height());
    }

    // Кнопки
    QDialogButtonBox *buttonBox = new QDialogButtonBox(&dlg);
    buttonBox->setGeometry(10, 240, 330, 30);
    QPushButton *createBtn = buttonBox->addButton("Создать", QDialogButtonBox::AcceptRole);
    QPushButton *openBtn = buttonBox->addButton("Открыть...", QDialogButtonBox::ActionRole);
    buttonBox->addButton(QDialogButtonBox::Cancel);

    QObject::connect(buttonBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(createBtn, &QPushButton::clicked, [&]() { dlg.done(1); });
    QObject::connect(openBtn, &QPushButton::clicked, [&]() { dlg.done(2); });

    int result = dlg.exec();

    if (result == 1) {
        QSize canvasSize(widthSpin->value(), heightSpin->value());
        scribbleArea->newProject(canvasSize);
    } else if (result == 2) {
        open();
    }
    // иначе остаётся 900×700
}

// ==================== НОВЫЙ ХОЛСТ ====================
void MainWindow::newCanvas()
{
    if (!maybeSave()) return;
    QDialog dlg(this);
    dlg.setWindowTitle("Размер изображения");
    dlg.setFixedSize(350, 250);

    QGroupBox *groupBox = new QGroupBox("Размер изображения", &dlg);
    groupBox->setGeometry(10, 10, 330, 195);

    QLabel *presetLabel = new QLabel("Предустановленный:", groupBox);
    presetLabel->setGeometry(10, 20, 150, 20);

    QComboBox *presetCombo = new QComboBox(groupBox);
    presetCombo->setGeometry(10, 40, 310, 25);
    presetCombo->addItem("800 × 600",       QSize(800, 600));
    presetCombo->addItem("1024 × 768",      QSize(1024, 768));
    presetCombo->addItem("1280 × 720",      QSize(1280, 720));
    presetCombo->addItem("A4 (книжная)",    QSize(595, 842));
    presetCombo->addItem("A4 (альбомная)",  QSize(842, 595));
    presetCombo->addItem("Свой размер",     QSize(0, 0));

    QLabel *widthLabel = new QLabel("Ширина:", groupBox);
    widthLabel->setGeometry(10, 75, 80, 20);
    QSpinBox *widthSpin = new QSpinBox(groupBox);
    widthSpin->setRange(1, 10000);
    widthSpin->setValue(800);
    widthSpin->setGeometry(100, 73, 100, 25);

    QLabel *pxLabelW = new QLabel("пикс.", groupBox);
    pxLabelW->setGeometry(205, 75, 40, 20);

    QLabel *heightLabel = new QLabel("Высота:", groupBox);
    heightLabel->setGeometry(10, 105, 80, 20);
    QSpinBox *heightSpin = new QSpinBox(groupBox);
    heightSpin->setRange(1, 10000);
    heightSpin->setValue(600);
    heightSpin->setGeometry(100, 103, 100, 25);

    QLabel *pxLabelH = new QLabel("пикс.", groupBox);
    pxLabelH->setGeometry(205, 105, 40, 20);

    QLabel *resLabel = new QLabel("Разрешение:", groupBox);
    resLabel->setGeometry(10, 135, 100, 20);
    QLineEdit *resValue = new QLineEdit("236,22", groupBox);
    resValue->setReadOnly(true);
    resValue->setGeometry(100, 133, 70, 22);
    QLabel *unitLabel = new QLabel("пикс/см", groupBox);
    unitLabel->setGeometry(175, 135, 50, 20);

    // Логика блокировки
    QObject::connect(presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     [&](int index) {
                         QSize size = presetCombo->itemData(index).toSize();
                         if (size.isValid() && size.width() > 0) {
                             widthSpin->setValue(size.width());
                             heightSpin->setValue(size.height());
                             widthSpin->setEnabled(false);
                             heightSpin->setEnabled(false);
                         } else {
                             widthSpin->setEnabled(true);
                             heightSpin->setEnabled(true);
                         }
                     });

    // Предзаполним текущим размером
    QSize curSize = scribbleArea->getCanvasSize();
    bool found = false;
    for (int i = 0; i < presetCombo->count(); ++i) {
        if (presetCombo->itemData(i).toSize() == curSize) {
            presetCombo->setCurrentIndex(i);
            found = true;
            break;
        }
    }
    if (!found) {
        presetCombo->setCurrentIndex(presetCombo->count() - 1);
        widthSpin->setValue(curSize.width());
        heightSpin->setValue(curSize.height());
    }

    // Кнопка
    QDialogButtonBox *buttonBox = new QDialogButtonBox(&dlg);
    buttonBox->setGeometry(10, 215, 330, 30);
    buttonBox->addButton("Сохранить", QDialogButtonBox::AcceptRole);
    buttonBox->addButton(QDialogButtonBox::Cancel);

    QObject::connect(buttonBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(buttonBox, &QDialogButtonBox::accepted, [&]() {
        dlg.done(1);
    });

    if (dlg.exec() == 1) {
        QSize canvasSize(widthSpin->value(), heightSpin->value());
        scribbleArea->newProject(canvasSize);
    }
}

// ==================== ДЕЙСТВИЯ ====================
void MainWindow::createActions()
{
    QString iconPath = QCoreApplication::applicationDirPath() + "/icons/";

    newAct = new QAction(QIcon(iconPath+"new.png"), "Новый...", this);
    newAct->setShortcut(QKeySequence::New);
    connect(newAct, &QAction::triggered, this, &MainWindow::newCanvas);

    openAct = new QAction(QIcon(iconPath+"open.png"), "Открыть...", this);
    openAct->setShortcut(QKeySequence::Open);
    connect(openAct, &QAction::triggered, this, &MainWindow::open);

    saveAct = new QAction(QIcon(iconPath+"save.png"), "Сохранить проект...", this);
    saveAct->setShortcut(QKeySequence::Save);
    connect(saveAct, &QAction::triggered, this, &MainWindow::save);

    freehandAct = new QAction(QIcon(iconPath+"brush.png"), "Кисть", this);
    connect(freehandAct, &QAction::triggered, this, &MainWindow::setFreehand);

    eraserAct = new QAction(QIcon(iconPath+"eraser.png"), "Ластик", this);
    connect(eraserAct, &QAction::triggered, this, &MainWindow::setEraser);

    lineAct = new QAction(QIcon(iconPath+"line.png"), "Линия", this);
    connect(lineAct, &QAction::triggered, this, &MainWindow::setLine);

    rectAct = new QAction(QIcon(iconPath+"rectangle.png"), "Прямоугольник", this);
    connect(rectAct, &QAction::triggered, this, &MainWindow::setRectangle);

    ellipseAct = new QAction(QIcon(iconPath+"ellipse.png"), "Эллипс", this);
    connect(ellipseAct, &QAction::triggered, this, &MainWindow::setEllipse);

    fillAct = new QAction(QIcon(iconPath+"fill.png"), "Заливка", this);
    connect(fillAct, &QAction::triggered, this, &MainWindow::setFill);

    handAct = new QAction(QIcon(iconPath+"hand.png"), "Рука", this);
    connect(handAct, &QAction::triggered, this, &MainWindow::setHandTool);

    zoomAct = new QAction(QIcon(iconPath+"zoom.png"), "Лупа", this);
    zoomAct->setToolTip("Левый клик — увеличить, Ctrl+клик — уменьшить\nCtrl+колёсико мыши — плавный зум");
    connect(zoomAct, &QAction::triggered, this, &MainWindow::setZoomTool);

    centerAct = new QAction(QIcon(iconPath+"center.png"), "Центрировать", this);
    connect(centerAct, &QAction::triggered, this, &MainWindow::centerCanvas);

    playAct = new QAction(QIcon(iconPath+"play.png"), "Воспроизвести", this);
    playAct->setToolTip("Запустить проигрывание");
    connect(playAct, &QAction::triggered, this, &MainWindow::playPause);

    stopAct = new QAction(QIcon(iconPath+"stop.png"), "Стоп", this);
    stopAct->setToolTip("Остановить проигрывание");
    stopAct->setEnabled(false);
    connect(stopAct, &QAction::triggered, this, &MainWindow::stop);

    onionAct = new QAction(QIcon(iconPath+"onion.png"), "Луковая кожа", this);
    onionAct->setCheckable(true);
    onionAct->setToolTip("Показать предыдущий/следующий кадр полупрозрачно");
    connect(onionAct, &QAction::toggled, scribbleArea, &ScribbleArea::setOnionSkinEnabled);

    exportFramesAct = new QAction(QIcon(iconPath+"export.png"), "Экспортировать кадры...", this);
    connect(exportFramesAct, &QAction::triggered, this, &MainWindow::exportFrames);

    colorAct = new QAction(QIcon(iconPath+"color.png"), "Цвет кисти...", this);
    connect(colorAct, &QAction::triggered, this, &MainWindow::penColor);

    widthAct = new QAction(QIcon(iconPath+"width.png"), "Толщина...", this);
    connect(widthAct, &QAction::triggered, this, &MainWindow::penWidth);

    undoAct = new QAction(QIcon(iconPath+"undo.png"), "Отменить", this);
    undoAct->setShortcut(QKeySequence::Undo);
    connect(undoAct, &QAction::triggered, scribbleArea, &ScribbleArea::undo);

    redoAct = new QAction(QIcon(iconPath+"redo.png"), "Повторить", this);
    redoAct->setShortcut(QKeySequence::Redo);
    connect(redoAct, &QAction::triggered, scribbleArea, &ScribbleArea::redo);

    clearAct = new QAction(QIcon(iconPath+"clear.png"), "Очистить холст", this);
    clearAct->setShortcut(QKeySequence());
    connect(clearAct, &QAction::triggered, this, &MainWindow::clear);

    connect(scribbleArea, &ScribbleArea::penColorChanged, this, [this](const QColor &c) {
        colorButton->setStyleSheet(QString("background-color: %1; border: 1px solid #888;").arg(c.name()));
    });

    notesAct = new QAction(QIcon(iconPath + "book.png"), "Заметки", this);
    notesAct->setCheckable(true);
    connect(notesAct, &QAction::triggered, this, &MainWindow::toggleNotes);
}

// ==================== МЕНЮ ====================
void MainWindow::createMenus()
{
    QMenu *fileMenu = menuBar()->addMenu("Файл");
    fileMenu->addAction(newAct);
    fileMenu->addAction(openAct);
    fileMenu->addAction(saveAct);
    fileMenu->addSeparator();
    fileMenu->addAction(exportFramesAct);

    QMenu *editMenu = menuBar()->addMenu("Правка");
    editMenu->addAction(undoAct);
    editMenu->addAction(redoAct);

    QMenu *toolsMenu = menuBar()->addMenu("Инструменты");
    toolsMenu->addAction(freehandAct);
    toolsMenu->addAction(eraserAct);
    toolsMenu->addSeparator();
    toolsMenu->addAction(lineAct);
    toolsMenu->addAction(rectAct);
    toolsMenu->addAction(ellipseAct);
    toolsMenu->addAction(fillAct);
    toolsMenu->addSeparator();
    toolsMenu->addAction(handAct);
    toolsMenu->addAction(zoomAct);

    QMenu *viewMenu = menuBar()->addMenu("Вид");
    viewMenu->addAction(centerAct);
    viewMenu->addAction(playAct);
    viewMenu->addAction(stopAct);
    viewMenu->addSeparator();
    viewMenu->addAction(onionAct);

    QMenu *optionsMenu = menuBar()->addMenu("Настройки");
    optionsMenu->addAction(colorAct);
    optionsMenu->addAction(widthAct);
    optionsMenu->addAction(clearAct);
}

// ==================== ПАНЕЛЬ ИНСТРУМЕНТОВ ====================
void MainWindow::createToolBars()
{
    QToolBar *toolBar = addToolBar("Tools");
    toolBar->setIconSize(QSize(16,16));
    toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);

    toolBar->addAction(newAct);
    toolBar->addAction(openAct);
    toolBar->addAction(saveAct);
    toolBar->addSeparator();

    toolBar->addAction(freehandAct);
    toolBar->addAction(eraserAct);
    toolBar->addAction(lineAct);
    toolBar->addAction(rectAct);
    toolBar->addAction(ellipseAct);
    toolBar->addAction(fillAct);
    toolBar->addSeparator();

    toolBar->addAction(handAct);
    toolBar->addAction(zoomAct);
    toolBar->addAction(centerAct);
    toolBar->addSeparator();

    colorButton = new QPushButton(this);
    colorButton->setFixedSize(24,24);
    colorButton->setToolTip("Текущий цвет (нажмите, чтобы изменить)");
    colorButton->setStyleSheet(QString("background-color: %1; border: 1px solid #888;").arg(scribbleArea->getPenColor().name()));
    connect(colorButton, &QPushButton::clicked, this, &MainWindow::penColor);
    toolBar->addWidget(colorButton);

    toolBar->addAction(widthAct);
    penWidthSlider = new QSlider(Qt::Horizontal, this);
    penWidthSlider->setRange(1,100);
    penWidthSlider->setValue(scribbleArea->getPenWidth());
    penWidthSlider->setMaximumWidth(120);
    penWidthSlider->setToolTip("Толщина кисти");
    connect(penWidthSlider, &QSlider::valueChanged, scribbleArea, &ScribbleArea::setPenWidth);
    toolBar->addWidget(penWidthSlider);

    penWidthLabel = new QLabel(QString::number(scribbleArea->getPenWidth()), this);
    penWidthLabel->setMinimumWidth(30);
    penWidthLabel->setAlignment(Qt::AlignCenter);
    penWidthLabel->setToolTip("Текущая толщина");
    connect(penWidthSlider, &QSlider::valueChanged, this, [this](int val){ penWidthLabel->setText(QString::number(val)); });
    toolBar->addWidget(penWidthLabel);

    // После ползунка толщины добавьте:
    toolBar->addSeparator();
    QLabel *smoothLabel = new QLabel("Сглаживание:", this);
    toolBar->addWidget(smoothLabel);

    smoothingSlider = new QSlider(Qt::Horizontal, this);
    smoothingSlider->setRange(0, 500);
    smoothingSlider->setValue(static_cast<int>(scribbleArea->smoothingDistance()));
    smoothingSlider->setMaximumWidth(120);
    connect(smoothingSlider, &QSlider::valueChanged, this, [this](int val) {
        scribbleArea->setSmoothingDistance(static_cast<qreal>(val));
    });
    toolBar->addWidget(smoothingSlider);

    toolBar->addAction(undoAct);
    toolBar->addAction(redoAct);
    toolBar->addAction(clearAct);
    toolBar->addAction(notesAct);
}

// ==================== ВРЕМЕННАЯ ШКАЛА ====================
void MainWindow::createTimeline()
{
    QString iconPath = QCoreApplication::applicationDirPath() + "/icons/";
    timelineToolBar = new QToolBar("Временная шкала", this);
    timelineToolBar->setMovable(false);
    timelineToolBar->setIconSize(QSize(16,16));

    QAction *addFrameAct = new QAction(QIcon(iconPath+"add_frame.png"), "Добавить кадр", this);
    QAction *dupFrameAct = new QAction(QIcon(iconPath+"dup_frame.png"), "Дублировать", this);
    QAction *delFrameAct = new QAction(QIcon(iconPath+"del_frame.png"), "Удалить", this);
    connect(addFrameAct, &QAction::triggered, this, &MainWindow::addFrame);
    connect(dupFrameAct, &QAction::triggered, this, &MainWindow::duplicateFrame);
    connect(delFrameAct, &QAction::triggered, this, &MainWindow::deleteFrame);

    timelineToolBar->addAction(addFrameAct);
    timelineToolBar->addAction(dupFrameAct);
    timelineToolBar->addAction(delFrameAct);
    timelineToolBar->addAction(onionAct);
    timelineToolBar->addSeparator();

    timelineToolBar->addAction(playAct);
    timelineToolBar->addAction(stopAct);
    timelineToolBar->addSeparator();

    frameList = new QListWidget(this);
    frameList->setFlow(QListWidget::LeftToRight);
    frameList->setFixedHeight(84);
    frameList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    frameList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    frameList->setSpacing(2);
    frameList->setSelectionMode(QAbstractItemView::SingleSelection);
    frameList->setIconSize(QSize(64,64));
    frameList->setGridSize(QSize(68,68));
    frameList->setUniformItemSizes(true);
    frameList->setStyleSheet(
        "QListWidget::item { border: none; background: transparent; }"
        "QListWidget::item:selected { border: none; background: transparent; }"
        );
    frameList->setFocusPolicy(Qt::NoFocus);
    connect(frameList, &QListWidget::itemClicked, this, &MainWindow::onFrameClicked);
    timelineToolBar->addWidget(frameList);

    fpsCombo = new QComboBox(this);
    fpsCombo->addItems({"6","12","24","30"});
    fpsCombo->setCurrentText("12");
    fpsCombo->setToolTip("Кадров в секунду");
    connect(fpsCombo, QOverload<int>::of(&QComboBox::activated), this, &MainWindow::setFps);
    timelineToolBar->addWidget(fpsCombo);

    addToolBar(Qt::BottomToolBarArea, timelineToolBar);

    connect(scribbleArea, &ScribbleArea::framesModified, this, &MainWindow::updateTimeline);
    connect(scribbleArea, &ScribbleArea::frameChanged, this, &MainWindow::updateTimeline);
    connect(scribbleArea, &ScribbleArea::frameContentModified, this, &MainWindow::updateFrameThumbnail);
    updateTimeline();
}

void MainWindow::updateTimeline()
{
    frameList->clear();
    int count = scribbleArea->frameCount();
    int cur = scribbleArea->currentFrameIndex();
    for (int i = 0; i < count; ++i) {
        QListWidgetItem *item = new QListWidgetItem();
        item->setData(Qt::UserRole, i);
        item->setSizeHint(QSize(68,68));

        QImage thumb = scribbleArea->getFrameImage(i).scaled(60, 60, Qt::KeepAspectRatio, Qt::SmoothTransformation);

        QPixmap icon(64, 64);
        icon.fill(Qt::transparent);
        QPainter p(&icon);
        p.setRenderHint(QPainter::Antialiasing);

        // Белая рамка (2px)
        p.setPen(QPen(Qt::white, 2));
        p.drawRect(1, 1, 62, 62);

        // Центрирование миниатюры
        int offsetX = (64 - thumb.width()) / 2;
        int offsetY = (64 - thumb.height()) / 2;
        p.drawImage(offsetX, offsetY, thumb);

        if (i == cur) {
            // Синяя рамка для текущего кадра (3px)
            p.setPen(QPen(QColor("#3399FF"), 3));
            p.drawRect(1, 1, 62, 62);
        }
        p.end();
        item->setIcon(icon);
        frameList->addItem(item);
    }
    frameList->viewport()->update();
}

void MainWindow::updateFrameThumbnail(int index)
{
    if (index < 0 || index >= frameList->count()) return;

    QImage thumb = scribbleArea->getFrameImage(index).scaled(60, 60, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    bool cur = (index == scribbleArea->currentFrameIndex());
    QListWidgetItem *item = frameList->item(index);
    QPixmap icon(64, 64);
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.setRenderHint(QPainter::Antialiasing);

    // Белая рамка (2px)
    p.setPen(QPen(Qt::white, 2));
    p.drawRect(1, 1, 62, 62);

    // Центрирование миниатюры
    int offsetX = (64 - thumb.width()) / 2;
    int offsetY = (64 - thumb.height()) / 2;
    p.drawImage(offsetX, offsetY, thumb);

    if (cur) {
        // Синяя рамка (3px)
        p.setPen(QPen(QColor("#3399FF"), 3));
        p.drawRect(1, 1, 62, 62);
    }
    p.end();
    item->setIcon(icon);
}

void MainWindow::onFrameClicked(QListWidgetItem *item)
{
    if (scribbleArea->isPlaying()) return;
    int index = item->data(Qt::UserRole).toInt();
    scribbleArea->switchToFrame(index);
}

void MainWindow::addFrame()       { if (!scribbleArea->isPlaying()) scribbleArea->addFrame(); }
void MainWindow::duplicateFrame() { if (!scribbleArea->isPlaying()) scribbleArea->duplicateFrame(); }
void MainWindow::deleteFrame()    { if (!scribbleArea->isPlaying()) scribbleArea->deleteFrame(); }

void MainWindow::playPause()
{
    if (scribbleArea->isPlaying()) {
        scribbleArea->stop();
        setEditingEnabled(true);
        playAct->setIcon(QIcon(":/icons/play.png"));
        stopAct->setEnabled(false);
    } else {
        scribbleArea->playPause();
        setEditingEnabled(false);
        playAct->setIcon(QIcon(":/icons/pause.png"));
        stopAct->setEnabled(true);
    }
}

void MainWindow::stop()
{
    if (scribbleArea->isPlaying()) {
        scribbleArea->stop();
        setEditingEnabled(true);
        playAct->setIcon(QIcon(":/icons/play.png"));
        stopAct->setEnabled(false);
    }
}

void MainWindow::setEditingEnabled(bool enabled)
{
    freehandAct->setEnabled(enabled);
    eraserAct->setEnabled(enabled);
    lineAct->setEnabled(enabled);
    rectAct->setEnabled(enabled);
    ellipseAct->setEnabled(enabled);
    fillAct->setEnabled(enabled);
    handAct->setEnabled(enabled);
    zoomAct->setEnabled(enabled);
    colorButton->setEnabled(enabled);
    penWidthSlider->setEnabled(enabled);
    undoAct->setEnabled(enabled);
    redoAct->setEnabled(enabled);
    clearAct->setEnabled(enabled);
    onionAct->setEnabled(enabled);

    QList<QAction*> actions = timelineToolBar->actions();
    for (QAction *a : actions) {
        if (a->text() != "Воспроизвести" && a->text() != "Стоп" && a->toolTip() != "Кадров в секунду")
            a->setEnabled(enabled);
    }
    frameList->setEnabled(enabled);
    fpsCombo->setEnabled(enabled);
}

void MainWindow::setFps(int) { scribbleArea->setFps(fpsCombo->currentText().toInt()); }

// ---------- Слоты инструментов ----------
void MainWindow::setFreehand()  { scribbleArea->setTool(ScribbleArea::Freehand); }
void MainWindow::setEraser()    { scribbleArea->setTool(ScribbleArea::Eraser); }
void MainWindow::setLine()      { scribbleArea->setTool(ScribbleArea::Line); }
void MainWindow::setRectangle() { scribbleArea->setTool(ScribbleArea::Rectangle); }
void MainWindow::setEllipse()   { scribbleArea->setTool(ScribbleArea::Ellipse); }
void MainWindow::setFill()      { scribbleArea->setTool(ScribbleArea::Fill); }
void MainWindow::setHandTool()  { scribbleArea->setTool(ScribbleArea::Hand); }
void MainWindow::setZoomTool()  { scribbleArea->setTool(ScribbleArea::Zoom); }
void MainWindow::centerCanvas() { scribbleArea->centerCanvas(); }

// ---------- Файлы ----------
void MainWindow::open()
{
    if (!maybeSave()) return;
    if (!scribbleArea) return;
    QString fileName = QFileDialog::getOpenFileName(this, "Открыть", "",
                                                    "Все поддерживаемые (*.png *.jpg *.jpeg *.bmp *.storyboard);;"
                                                    "Изображения (*.png *.jpg *.jpeg *.bmp);;"
                                                    "Проект Storyboard (*.storyboard)");
    if (!fileName.isEmpty()) {
        if (fileName.endsWith(".storyboard", Qt::CaseInsensitive)) {
            if (!scribbleArea->loadProject(fileName))
                QMessageBox::warning(this, "Ошибка", "Не удалось загрузить проект");
        } else {
            if (!scribbleArea->loadImage(fileName))
                QMessageBox::warning(this, "Ошибка", "Не удалось открыть файл");
        }
    }
}

void MainWindow::save()
{
    if (!scribbleArea) return;
    QString fileName = QFileDialog::getSaveFileName(this, "Сохранить проект", "",
                                                    "Storyboard (*.storyboard)");
    if (!fileName.isEmpty()) {
        if (!scribbleArea->saveProject(fileName))
            QMessageBox::warning(this, "Ошибка", "Не удалось сохранить проект");
    }
}

void MainWindow::exportFrames()
{
    // Диалог для выбора папки
    QString dir = QFileDialog::getExistingDirectory(this, "Выберите папку для экспорта");
    if (dir.isEmpty()) return;

    // Диалог настроек экспорта
    QDialog dlg(this);
    dlg.setWindowTitle("Настройки экспорта");
    QFormLayout *form = new QFormLayout(&dlg);

    QLineEdit *nameEdit = new QLineEdit("frame");
    form->addRow("Базовое имя:", nameEdit);

    QSpinBox *startSpin = new QSpinBox;
    startSpin->setRange(0, 9999);
    startSpin->setValue(0);
    form->addRow("Начальный номер:", startSpin);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() == QDialog::Accepted) {
        QString baseName = nameEdit->text().trimmed();
        if (baseName.isEmpty()) baseName = "frame";
        int startNum = startSpin->value();
        QStringList exported = scribbleArea->exportFrames(dir, baseName, startNum);
        QMessageBox::information(this, "Экспорт завершён",
                                 QString("Сохранено %1 кадров").arg(exported.size()));
    }
}

void MainWindow::penColor()
{
    QColor newColor = QColorDialog::getColor(scribbleArea->getPenColor(), this);
    if (newColor.isValid()) {
        scribbleArea->pickColor(newColor);
        // colorButton обновится автоматически через сигнал penColorChanged
    }
}

void MainWindow::penWidth()
{
    bool ok;
    int newWidth = QInputDialog::getInt(this, "Толщина кисти", "Введите толщину (1-100):",
                                        scribbleArea->getPenWidth(), 1, 100, 1, &ok);
    if (ok) {
        scribbleArea->setPenWidth(newWidth);
        if (penWidthSlider) penWidthSlider->setValue(newWidth);
    }
}

void MainWindow::clear()
{
    scribbleArea->clearImage();
}

bool MainWindow::maybeSave()
{
    if (!scribbleArea || !scribbleArea->isModified())
        return true;

    int ret = QMessageBox::warning(this, "Несохранённые изменения",
                                   "Проект был изменён. Сохранить его перед продолжением?",
                                   QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

    switch (ret) {
    case QMessageBox::Save:
        save();   // вызовет saveProject()
        return true;  // продолжить, даже если сохранение не удалось (пользователь получил предупреждение)
    case QMessageBox::Discard:
        return true;
    case QMessageBox::Cancel:
    default:
        return false;
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (maybeSave())
        event->accept();
    else
        event->ignore();
}

void MainWindow::toggleNotes()
{
    if (notesDock->isVisible()) {
        notesDock->hide();
        notesAct->setChecked(false);
    } else {
        notesDock->show();
        notesAct->setChecked(true);
        // Обновить текст при открытии
        onFrameChangedForNotes(scribbleArea->currentFrameIndex());
    }
}

void MainWindow::onNotesTextChanged()
{
    if (updatingNotes) return;
    int idx = scribbleArea->currentFrameIndex();
    scribbleArea->setFrameNote(idx, notesEdit->toPlainText());
}

void MainWindow::onFrameChangedForNotes(int index)
{
    if (scribbleArea && index >= 0 && index < scribbleArea->frameCount()) {
        updatingNotes = true;
        notesEdit->setPlainText(scribbleArea->frameNote(index));
        updatingNotes = false;
    }
}