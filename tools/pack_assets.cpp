// Optional build utility. Only writes to a separate, empty thumbnail directory.
#include <QCoreApplication>
#include <QDir>
#include <QImage>
#include <QImageWriter>
#include <QTextStream>

int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    const auto args=app.arguments();
    if (args.size()!=3) return 1;
    QDir source(args[1]),dest(args[2]);
    if (!source.exists() || !dest.mkpath(".") || !dest.isEmpty()) return 2;
    const auto files=source.entryList({"*.png"},QDir::Files);
    if (files.isEmpty()) return 3;
    for (const QString &file:files) {
        QImage full(source.filePath(file));
        if (full.isNull()) return 4;
        auto thumb=full.width()>192 || full.height()>192
            ? full.scaled(192,192,Qt::KeepAspectRatio,Qt::SmoothTransformation) : full;
        for (const auto &key:full.textKeys()) thumb.setText(key,full.text(key));
        if (!thumb.save(dest.filePath(file),"PNG")) return 5;
        QImage check(dest.filePath(file));
        if (check.isNull() || check.size()!=thumb.size()) return 6;
        for (const auto &key:full.textKeys()) if (full.text(key)!=check.text(key)) return 7;
    }
    QTextStream(stdout)<<files.size()<<" thumbnails"<<Qt::endl;
}
