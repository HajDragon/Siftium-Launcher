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

#include "SiftiumTextCodec.h"

#include <QGlobalStatic>
#include <QHash>
#include <QList>
#include <QStringEncoder>

#include <optional>

static QHash<QStringConverter::Encoding, SiftiumTextCodec*>*
    static_hash_quazip_codecs = nullptr;

class SiftiumTextCodecCleanup
{
public:
    explicit SiftiumTextCodecCleanup()
    {
    }
    ~SiftiumTextCodecCleanup()
    {
        if (static_hash_quazip_codecs)
        {
            QList<SiftiumTextCodec*> list_quazip_codecs =
                static_hash_quazip_codecs->values();
            qDeleteAll(list_quazip_codecs.begin(), list_quazip_codecs.end());
            static_hash_quazip_codecs->clear();
            delete static_hash_quazip_codecs;
            static_hash_quazip_codecs = nullptr;
        }
    }
};

Q_GLOBAL_STATIC(SiftiumTextCodecCleanup, createSiftiumTextCodecCleanup)

SiftiumTextCodec::SiftiumTextCodec()
{
}

void SiftiumTextCodec::setup()
{
    if (static_hash_quazip_codecs)
    {
        return;
    }
    (void)createSiftiumTextCodecCleanup();

    static_hash_quazip_codecs =
        new QHash<QStringConverter::Encoding, SiftiumTextCodec*>;
}

SiftiumTextCodec* SiftiumTextCodec::codecForName(const QByteArray& name)
{
    SiftiumTextCodec::setup();
    QStringConverter::Encoding encoding = QStringConverter::Utf8;

    std::optional<QStringConverter::Encoding> opt_encoding =
        QStringConverter::encodingForName(name);
    if (opt_encoding != std::nullopt)
    {
        encoding = opt_encoding.value();
    }
    if (static_hash_quazip_codecs->contains(encoding))
    {
        return static_hash_quazip_codecs->value(encoding);
    }

    SiftiumTextCodec* codec = new SiftiumTextCodec();

    codec->mEncoding = encoding;
    static_hash_quazip_codecs->insert(encoding, codec);
    return codec;
}

SiftiumTextCodec* SiftiumTextCodec::codecForLocale()
{
    SiftiumTextCodec::setup();
    return SiftiumTextCodec::codecForName(
        QStringConverter::nameForEncoding(QStringConverter::System));
}

QByteArray SiftiumTextCodec::fromUnicode(const QString& str) const
{
    auto from = QStringEncoder(mEncoding);
    return from(str);
}

QString SiftiumTextCodec::toUnicode(const QByteArray& a) const
{
    auto to = QStringDecoder(mEncoding);
    return to(a);
}

SiftiumTextDecoder::SiftiumTextDecoder(const SiftiumTextCodec* codec)
    : m_decoder(codec ? codec->mEncoding : QStringConverter::System)
{
}

SiftiumTextDecoder::SiftiumTextDecoder(QStringConverter::Encoding encoding)
    : m_decoder(encoding)
{
}

QString SiftiumTextDecoder::toUnicode(const QByteArray& data)
{
    return m_decoder(data);
}
