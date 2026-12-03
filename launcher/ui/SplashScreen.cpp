// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Siftium Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "SplashScreen.h"

#include <QGuiApplication>
#include <QPainter>
#include <QPropertyAnimation>
#include <QScreen>
#include <QTimer>

SplashScreen::SplashScreen(const QString& animationPath, int durationMs)
    : QWidget(nullptr,
              Qt::SplashScreen | Qt::FramelessWindowHint |
                  Qt::WindowStaysOnTopHint),
      m_movie(animationPath)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("Click to skip"));

    // Half the screen width, keeping the animation's aspect ratio.
    m_movie.jumpToFrame(0);
    auto screen = QGuiApplication::primaryScreen()->availableGeometry();
    QSize frame = m_movie.currentImage().size();
    if (!m_movie.isValid())
        qWarning() << "Splash animation" << animationPath
                   << "could not be loaded:" << m_movie.lastErrorString();
    if (frame.isEmpty())
        frame = QSize(1280, 720);
    resize(frame.scaled(screen.width() / 2, screen.height() / 2,
                        Qt::KeepAspectRatio));
    move(screen.center() - rect().center());

    connect(&m_movie, &QMovie::frameChanged, this,
            qOverload<>(&QWidget::update));
    m_movie.start();
    QTimer::singleShot(durationMs, this, &SplashScreen::close_);
}

void SplashScreen::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(rect(), m_movie.currentImage());
}

void SplashScreen::mousePressEvent(QMouseEvent*)
{
    close_();
}

void SplashScreen::close_()
{
    if (m_closing)
        return;
    m_closing = true;
    auto fade = new QPropertyAnimation(this, "windowOpacity", this);
    fade->setDuration(350);
    fade->setStartValue(1.0);
    fade->setEndValue(0.0);
    connect(fade, &QPropertyAnimation::finished, this,
            [this]
            {
                emit finished();
                close();
            });
    fade->start();
}
