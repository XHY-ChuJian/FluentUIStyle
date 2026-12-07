#pragma once

#include <QMainWindow>

class DemoWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit DemoWindow( const QString& styleLine, QWidget* parent = nullptr );
};
