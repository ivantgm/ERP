#pragma once

#include "Decimal.h"
#include <wx/string.h>
#include <nlohmann/json.hpp>
#include <list>
#include <map>
#include <string>
#include <vector>

// Monta o XML da NF-e na ordem do catalogo dos schemas (ver ClassSchemaNFe), e nao em uma ordem escrita
// no codigo. Quem usa so diz o caminho de cada campo, como "dest/enderDest/xLgr", a partir de infNFe:
//
//     ClassXmlNFe xml;
//     xml.Raiz().Por("ide/natOp", wxString("Venda"));
//     const ClassXmlNFe::Grupo item = xml.Raiz().Novo("det"); // grupo que se repete
//     item.Por("prod/vProd", 10.5);                           // sai como 10.50
//     const std::string texto = xml.InfNFe();                 // confere, e lanca ERPException
//
// O texto ja sai na forma canonica (C14N), sem espacos entre as tags, para ser assinado como esta.
// Os schemas oficiais ficam na pasta "esquemas", ao lado do executavel. Pacote novo da Sefaz: troque os
// arquivos dela e rode o Completar layout do conversor.
class ClassXmlNFe
{
    struct Campo // do catalogo
    {
        std::string nome;
        std::string caminho;
        const nlohmann::ordered_json* no = nullptr;
        std::list<Campo> filhos;
        bool EhGrupo(void) const { return no && no->at("tipo") == "grupo"; }
        bool EhDecimal(void) const { return no && no->at("tipo") == "decimal"; }
        bool Requerido(void) const { return no && no->at("requerido") == true; }
        const Campo* Filho(const std::string& nome) const;
    };
    struct No // do XML
    {
        const Campo* campo = nullptr;
        std::string texto; // UTF-8, sem os escapes
        std::list<No> filhos;
        No* Filho(const Campo* campo);
        const No* Filho(const Campo* campo) const { return const_cast<No*>(this)->Filho(campo); }
    };

public:
    using Json = nlohmann::ordered_json;

    // Um grupo do XML, para por campos nele. Vale enquanto a ClassXmlNFe existir.
    class Grupo
    {
    public:
        // Cria os grupos que faltarem no caminho; em um que se repete, usa o ultimo. Valor vazio ou null nao
        // entra. O valor e escrito conforme o tipo do campo no schema.
        void Por(const std::string& caminho, const Json& valor) const;
        void Por(const std::string& caminho, const wxString& texto) const { Por(caminho, Json(texto.utf8_string())); }
        void Por(const std::string& caminho, const Decimal& valor) const { Por(caminho, valor.Json()); }
        // Mais uma vez um grupo que se repete.
        Grupo Novo(const std::string& caminho) const;
        bool Tem(const std::string& caminho) const { return !Achar(*no, caminho).empty(); }
        Decimal Ler(const std::string& caminho) const { return SomarEm(*no, caminho); } // a soma, se repetir; 0 se nao houver

    private:
        friend class ClassXmlNFe;
        explicit Grupo(No& no) : no(&no) {}
        No* no;
        No& Abrir(const std::string& caminho, bool novo) const;
    };

    ClassXmlNFe(void); // na primeira vez, le os schemas. Lanca ERPException.

    Grupo Raiz(void) { return Grupo(raiz); }

    // Se o schema tem este campo, e o grupo que um CST ou CSOSN abre: Situacao("ICMS", "CST", "00") e "ICMS00".
    // Vazio se nao houver.
    static bool Existe(const std::string& caminho);
    static std::string Situacao(const std::string& imposto, const std::string& campo, const wxString& valor);

    // Soma dos campos com este caminho, em todas as repeticoes. "*" e qualquer grupo.
    Decimal Somar(const std::string& caminho) const { return SomarEm(raiz, caminho); }
    bool Tem(const std::string& caminho) const { return !Achar(raiz, caminho).empty(); } // aceita "*"

    // Como chamar um campo, pelo caminho, nas mensagens. Sem nome, aparece o do XML.
    void SetNomes(const std::map<std::string, wxString>& nomes) { this->nomes = nomes; }

    // O elemento infNFe com o xmlns, como entra na assinatura. Antes, tira o que ficou zerado e a Sefaz nao aceita
    // zerado, completa os totais e confere cada campo. Lanca ERPException com o nome do campo e o item.
    std::string InfNFe(void);

    // Confere o que vai ser enviado, ja assinado, com o XSD oficial. Lanca ERPException.
    static void ConferirNoEsquema(const std::string& texto, const wxString& esquema = "nfe_v4.00.xsd");

    // O texto como a NF-e aceita: sem quebras de linha nem espacos sobrando, e so com letras do Latin-1.
    static wxString Limpar(const wxString& texto);
    static std::string Escapar(const std::string& texto); // para um texto entre as tags

private:
    struct Catalogo;
    static const Catalogo& LerCatalogo(void);

    No raiz;
    std::map<std::string, wxString> nomes;

    static std::string Escrever(const Campo& campo, const Json& valor);
    static std::vector<const No*> Achar(const No& no, const std::string& caminho);
    static Decimal SomarEm(const No& no, const std::string& caminho);
    void Acertar(No& no, const wxString& onde) const;
    void TirarZerados(No& no) const;
    void ConferirRequeridos(No& no, const wxString& onde) const;
    void ConferirValor(const No& no, const wxString& onde) const;
    wxString Nome(const Campo& campo) const;
    static void Serializar(const No& no, std::string& texto, const std::string& atributos = std::string());
};
