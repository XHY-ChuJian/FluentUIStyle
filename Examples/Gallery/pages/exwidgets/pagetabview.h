#pragma once

#include <QFrame>

class PageTabView final : public QFrame
{
    Q_OBJECT

public:
    explicit PageTabView( QWidget* parent = nullptr );
};
