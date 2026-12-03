#pragma once
#include "BookBase.h"
#include "HtmlParser.h"
#include <map>

struct FileData
{
    char *data;
    int size;
    bool ownData = true;
};

struct Manifest
{
    std::string id;
    std::string href;
    std::string mediaType;
};

struct Navpoint
{
    std::string id;
    std::string href;
    std::string text;
    int order;
};

struct CoverMani
{
    std::string xhtmlHref; // cover.xhtml
    std::string imageHref; // cover.jpg
};

typedef std::map<std::string, FileData> Files;      // href, fileData
typedef std::map<std::string, Manifest> Manifests;  // id, Manifest
typedef std::vector<Manifest*>          Spines;
typedef std::map<std::string, Navpoint> Navpoints;  // href, Navpoint

struct Epub
{
    virtual ~Epub() {}

    std::string ocf;
    std::string opf;
    std::string nav; // EPUB 3 nav.xhtml
    std::string ncx; // EPUB 2 toc.ncx
    Manifests   manifests;
    Spines      spines;
    Navpoints   navpoints;
    CoverMani   cover;
};

struct AnchorInfo
{
    std::string anchorId;
    std::string fullNavKey;
};

struct SlicedHtmlPart
{
    std::string xhtml;
    std::vector<std::string> navKeys;
};

class BookEpub : public BookBase
{
public:
    BookEpub(const std::wstring& fileName);
    virtual ~BookEpub();
    virtual BookType type() const;

protected:
    virtual BookErrno parseBook();
    virtual bool loadBook(Files& files);
    virtual void freeBook(Files& files);
    virtual bool parseOcf(Files& files);
    virtual bool parseOpf(Files& files);
    virtual bool parseNav(Files& files);
    virtual bool parseNcx(Files& files);
    virtual bool parseCover(Files& files);
    virtual bool parseChapters(Files& files);
    virtual bool parseOps(FileData& file, wchar_t **text, int *len, wchar_t **title, int *tlen, bool needTitle,
                          const std::string& baseHref = std::string(), Files* allFiles = nullptr,
                          std::vector<BookImage>* images = nullptr);
    // 正文插图：按出现顺序收集，index 在正文装配完成后回填
    virtual const BookImage* image(int index) const;
    void extractBodyText(const xmlNode* node, std::string& out, const std::string& baseHref,
                         Files* allFiles, std::vector<BookImage>* images);
    void addImage(const std::string& baseHref, const std::string& src, Files* allFiles,
                  std::vector<BookImage>* images);

    // split html is written by AI
    virtual bool splitHtmlByNavpoints(Files& files);
    bool splitHtmlByAnchors(const char* data, int size, const std::vector<AnchorInfo>& anchors, std::vector<SlicedHtmlPart>& parts);

protected:
    virtual std::string formatHref(const std::string& base, const std::string& href);
    std::string decodeHref(const std::string& href);
    std::string resolveHref(const std::string& base, const std::string& href);

protected:
    Epub* m_epub;
    std::vector<BookImage> m_images;   // 正文插图，index 指向正文里的 IMG_CHAR
};