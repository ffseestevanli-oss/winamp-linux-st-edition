#pragma once
#include <QPixmap>
#include <QString>
class WinampBitmaps {
public:
    static WinampBitmaps& instance() {
        static WinampBitmaps inst;
        return inst;
    }
    
    bool loadAll(const QString &resourcePath) {
        basePath = resourcePath;
        
        auto loadBmp = [&](const QString &name) { return QPixmap(skinFile(basePath, name)); };
        
        // Load all classic Winamp bitmaps
        main = loadBmp("MAIN.BMP");
        cbuttons = loadBmp("CBUTTONS.BMP");
        titlebar = loadBmp("titlebar.bmp");
        numbers = loadBmp("numbers.bmp");
        numbers_ex = loadBmp("nums_ex.bmp");  // Extended numbers with animated colon (optional)
        text = loadBmp("text.bmp");
        playpaus = loadBmp("PLAYPAUS.BMP");
        monoster = loadBmp("MONOSTER.BMP");
        posbar = loadBmp("POSBAR.BMP");
        volume = loadBmp("volume.bmp");
        balance = loadBmp("BALANCE.BMP");
        shufrep = loadBmp("SHUFREP.BMP");
        eqmain = loadBmp("Eqmain.bmp");
        pledit = loadBmp("Pledit.bmp");
        video = loadBmp("video.bmp");
        gen = loadBmp("gen.bmp");
        genex = loadBmp("genex.bmp");
        ownGen = !gen.isNull();
        ownPledit = !pledit.isNull();
        
        // Load custom visualization colors if present (Windows viscolor.txt format)
        loadVisColors(basePath);
        
        return !main.isNull();
    }
    
    // Load any missing bitmaps from an additional fallback path
    void loadMissing(const QString &fallbackPath) {
        auto tryLoad = [&](QPixmap &pm, const QString &name) {
            if (pm.isNull()) {
                pm = QPixmap(skinFile(fallbackPath, name));
            }
        };
        tryLoad(main, "MAIN.BMP");
        tryLoad(cbuttons, "CBUTTONS.BMP");
        tryLoad(titlebar, "titlebar.bmp");
        tryLoad(numbers, "numbers.bmp");
        tryLoad(numbers_ex, "nums_ex.bmp");  // Optional extended numbers
        tryLoad(text, "text.bmp");
        tryLoad(playpaus, "PLAYPAUS.BMP");
        tryLoad(monoster, "MONOSTER.BMP");
        tryLoad(posbar, "POSBAR.BMP");
        tryLoad(volume, "volume.bmp");
        tryLoad(balance, "BALANCE.BMP");
        tryLoad(shufrep, "SHUFREP.BMP");
        tryLoad(eqmain, "Eqmain.bmp");
        tryLoad(pledit, "Pledit.bmp");
        tryLoad(video, "video.bmp");
        tryLoad(gen, "gen.bmp");
        tryLoad(genex, "genex.bmp");
    }
    
    QPixmap main, cbuttons, titlebar, numbers, numbers_ex, text;
    QPixmap playpaus, monoster, posbar, volume, balance, shufrep;
    QPixmap eqmain, pledit, video, gen, genex;
    QString basePath;
    // Whether the skin has these itself, not only the default skin's in their place
    bool ownGen = false;
    bool ownPledit = false;
    
private:
    WinampBitmaps() {}
};
