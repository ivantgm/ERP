#pragma once

#include "Decimal.h"
#include <wx/string.h>
#include <wx/xml/xml.h>
#include <string>
#include <vector>

// Le o XML de uma NF-e ou NFC-e, e mostra os valores dele como no papel. E para quem desenha os documentos dela (ver
// ClassDanfe e ClassDanfeNFCe).
namespace LeitorNFe
{
    // Um grupo do XML. O que nao existe tambem e um, vazio, para ler sem perguntar antes.
    class Grupo
    {
    public:
        explicit Grupo(const wxXmlNode* no = nullptr) : no(no) {}
        bool Existe(void) const { return no != nullptr; }
        wxString Nome(void) const { return no ? no->GetName() : wxString(); }
        std::vector<Grupo> Filhos(const wxString& nome = wxString()) const;
        Grupo Abrir(const wxString& caminho) const; // o primeiro; "*" e qualquer nome
        bool Tem(const wxString& caminho) const { return Abrir(caminho).Existe(); }
        wxString Texto(void) const; // o dele mesmo
        wxString Texto(const wxString& caminho) const { return Abrir(caminho).Texto(); }
        Decimal Numero(const wxString& caminho) const; // 0 se nao houver
        wxString Atributo(const wxString& nome) const { return no ? no->GetAttribute(nome) : wxString(); }

    private:
        const wxXmlNode* no;
    };

    class Documento
    {
    public:
        explicit Documento(const std::string& texto); // lanca ERPException se nao for um XML
        Grupo Achar(const wxString& nome) const; // o elemento com este nome, na raiz ou dentro dela

    private:
        wxXmlDocument xml;
    };

    // Os valores com o IBS, a CBS e o Seletivo dentro.
    struct Comercial
    {
        Decimal produto, desconto, frete, seguro, outras;
        Comercial& operator+=(const Comercial& outro);
    };

    // Os grupos principais da nota.
    class Nota
    {
    public:
        explicit Nota(const std::string& texto); // com o protocolo ou so assinada. Lanca ERPException

        // De um item, e a soma dos que contam no total. Se o IBS, a CBS e o Seletivo sao cobrados por fora, ja vem com eles.
        Comercial Valores(const Grupo& det) const;
        Comercial Soma(void) const;
        Decimal Total(void) const; // o que o cliente paga

    private:
        const Documento xml;

    public:
        const Grupo nota, ide, emit, dest, total, suplemento, protocolo;
        const wxString chave;
        const std::vector<Grupo> dets;
        bool por_fora = false; // o IBS, a CBS e o Seletivo foram somados ao preco do XML
    };

    // "1234.5" vira "1.234,50". As casas alem das minimas so aparecem se nao forem zero.
    wxString Mostrar(const Decimal& valor, int casas = 2, int maximo = 0);
    wxString Data(const wxString& iso); // so o dia, de uma data com ou sem a hora
    wxString Hora(const wxString& iso);
    wxString Mascarar(const wxString& texto, std::initializer_list<const char*> mascaras);
    wxString DocumentoDe(const Grupo& pessoa); // CNPJ ou CPF, com a mascara
    wxString NumeroDaNota(const Grupo& ide);
    wxString Serie(const Grupo& ide);
    wxString ChaveEmGrupos(const wxString& chave);
    wxString Rua(const Grupo& endereco); // com o numero e o complemento
}
