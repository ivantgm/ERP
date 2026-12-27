#include "ArquivoBanco.h"
#include "ClassException.h"
#include <wx/tokenzr.h>

wxString ArquivoBanco::Texto(void) const
{
    return "@" + tabela + "|" + coluna + "|" + coluna_chave + "|" + chave + wxString::Format("|%ld", bytes);
}

ArquivoBanco ArquivoBanco::Ler(const wxString& texto)
{
    const wxArrayString partes = wxStringTokenize(texto.Mid(1), "|", wxTOKEN_RET_EMPTY_ALL);
    ArquivoBanco arquivo;
    if (!Eh(texto) || partes.size() != 5 || !partes[4].ToLong(&arquivo.bytes)) {
        throw ERPException(L"O endereço do arquivo no banco não está no formato esperado.");
    }
    arquivo.tabela = partes[0];
    arquivo.coluna = partes[1];
    arquivo.coluna_chave = partes[2];
    arquivo.chave = partes[3];
    return arquivo;
}
