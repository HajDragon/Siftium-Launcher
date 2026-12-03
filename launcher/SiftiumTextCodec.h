// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Siftium Launcher
 *  Copyright (c) 2026 crueter <crueter@crueter.xyz>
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
 *
 */

// This file has been adapted from QuaZip's implementation, which is licensed
// under the LGPL 2.1 or later.

#pragma once

#include <QByteArray>
#include <QString>
#include <QtGlobal>

#include <QStringConverter>
#include <QStringDecoder>

class SiftiumTextCodec
{
public:
    explicit SiftiumTextCodec();

    QByteArray fromUnicode(const QString& str) const;
    QString toUnicode(const QByteArray& a) const;

    QStringConverter::Encoding encoding() const
    {
        return mEncoding;
    }

    static SiftiumTextCodec* codecForName(const QByteArray& name);
    static SiftiumTextCodec* codecForLocale();

protected:
    static void setup();
    QStringConverter::Encoding mEncoding = QStringConverter::Utf8;

    friend class SiftiumTextDecoder;
};

class SiftiumTextDecoder
{
public:
    explicit SiftiumTextDecoder(const SiftiumTextCodec* codec);
    explicit SiftiumTextDecoder(
        QStringConverter::Encoding encoding = QStringConverter::System);

    QString toUnicode(const QByteArray& data);

private:
    QStringDecoder m_decoder;
};
