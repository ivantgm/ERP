#pragma once

#include <wx/string.h>

// Onde esta um arquivo que ainda nao foi lido do banco. O registro guarda este endereco, em
// texto, no lugar do conteudo, e quem precisar da imagem a busca com ClassCadastro::LerArquivo().
// Assim, abrir um produto com dez fotos nao le nenhuma.
struct ArquivoBanco
{
    wxString tabela;
    wxString coluna;
    wxString coluna_chave;
    wxString chave;
    long bytes = 0;

    wxString Texto(void) const; // como em "@produto_foto|arquivo|id|12|34567"

    static bool Eh(const wxString& texto) { return texto.StartsWith("@"); } // o conteudo, em hexadecimal, nunca comeca assim
    static ArquivoBanco Ler(const wxString& texto); // lanca ERPException se nao for um endereco
};
