#pragma once

#include "ClassCadastro.h"
#include "ClassXmlNFe.h"
#include <wx/datetime.h>
#include <string>

// Transforma uma nota do layout "nota_fiscal" no elemento infNFe da NF-e, modelo 55, ou da NFC-e, modelo 65. O que a
// NFC-e tem a mais esta na ClassNFCe.
//
// O que tem o atributo "nfe" no layout vai sozinho para o caminho que ele diz. Aqui fica so o que nao e uma copia
// direta: o emitente, a transportadora, os totais, as parcelas e o que a NF-e pede e a tela nao tem.
class ClassNFe
{
public:
    using Json = ClassCadastro::Json;

    struct Emissao
    {
        int ambiente = 2;
        int codigo_uf = 0;
        int serie = 0;
        long numero = 0;
        wxString codigo; // cNF, com 8 numeros
        int forma = 1;         // tpEmis: 1 normal, 6 e 7 pela SVC, e 9 a NFC-e sem a Sefaz
        wxString contingencia; // data e hora em que ela comecou, no estado; vazio na normal
        wxString motivo;       // dela
    };

    // "estrutura" e a do layout da nota. "nota" e o registro, como a ClassCadastro leu.
    ClassNFe(ClassDatabase& database, const Json& estrutura, const Json& nota, const Emissao& emissao);

    const wxString& Chave(void) const { return chave; }
    // Lanca ERPException com o que falta na nota ou nos cadastros.
    std::string Montar(void);

    // Codigo aleatorio, dos que a Sefaz aceita para uma nota com este numero.
    static wxString NovoCodigo(long numero);
    // Data e hora de agora no estado, e a diferenca dele para o UTC, como "-03:00".
    static wxDateTime Agora(const wxString& uf, wxString& fuso);

private:
    ClassDatabase& database;
    const Json& estrutura;
    const Json& nota;
    const Emissao emissao;
    ClassXmlNFe xml;
    ClassXmlNFe::Grupo raiz;
    wxString chave;
    wxString uf;       // da empresa
    wxString emitida;  // dhEmi
    wxString natureza; // tipo
    const bool nfce;
    std::map<std::string, wxString> nomes;

    // Troca o "*" do caminho pelo grupo do CST; vazio se o campo nao entra nesta nota.
    using Caminho = std::function<std::string(const std::string&)>;
    void PorNomes(const Json& campos);
    void PorCampos(const Json& campos, const Json& valores, const ClassXmlNFe::Grupo& grupo, const std::string& prefixo, const Caminho& caminho = nullptr);
    void PorLookup(const wxString& tabela, const std::string& destino, const Json& valor, const ClassXmlNFe::Grupo& grupo);

    void MontarIde(void);
    void MontarEmitente(void);
    void MontarDestinatario(void);
    void CompletarEndereco(void); // o do destinatario
    void MontarItem(const Json& item, int numero);
    void CompletarImpostos(const ClassXmlNFe::Grupo& det, const std::map<std::string, std::string>& grupos) const;
    void MontarLotes(const Json& item, const ClassXmlNFe::Grupo& det);
    void MontarTotais(void);
    void MontarInscricaoST(void);
    void MontarTransporte(void);
    void MontarPagamento(void);
    void MontarObservacoes(void);
};
