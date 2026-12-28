// Do ERP, no lugar do woff2converter.cpp da wxPdfDocument, que precisa da biblioteca woff2: o ERP nao usa fontes
// neste formato. Sem conversao, a wxPdfDocument avisa que o arquivo da fonte nao vale.
#include "woff2converter.h"

bool Woff2Converter::IsWoff2Font(wxInputStream*)
{
    return false;
}

wxMemoryInputStream* Woff2Converter::Convert(wxInputStream*)
{
    return nullptr;
}
