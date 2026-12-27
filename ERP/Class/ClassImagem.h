#pragma once

#include <wx/image.h>
#include <wx/string.h>

// Imagens guardadas no banco, como as fotos dos produtos. O conteudo e sempre um JPG ou um PNG,
// em hexadecimal, como em LerArquivoHex(). Falhas: ERPException.
class ClassImagem
{
public:
    // Em pixels. Sao os do Mercado Livre, que reduz a maior e recusa a menor.
    static const int LADO_MAXIMO = 1920;
    static const int LADO_MINIMO = 500;

    // Le a imagem de um arquivo, para gravar. Um JPG ou PNG de tamanho normal fica exatamente
    // como esta. O resto vira um JPG: a grande demais e reduzida, a de outro formato e
    // convertida, e a foto de celular, que so diz de que lado esta, e virada.
    static wxString LerArquivo(const wxString& arquivo);

    static wxImage DoHex(const wxString& hex);
    static wxString ParaHex(wxImage imagem); // em JPG
};
