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

#pragma once

#include <QMovie>
#include <QWidget>

/**
 * The animated Siftium splash, shown on first launch. It plays for a few
 * seconds (a click skips it), fades out, emits finished() and deletes itself.
 */
class SplashScreen : public QWidget
{
    Q_OBJECT
public:
    explicit SplashScreen(const QString& animationPath, int durationMs = 3500);

signals:
    void finished();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    void close_();

    QMovie m_movie;
    bool m_closing = false;
};
