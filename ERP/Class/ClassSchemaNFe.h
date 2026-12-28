#pragma once

#include <wx/string.h>
#include <wx/xml/xml.h>
#include <nlohmann/json.hpp>
#include <map>
#include <memory>
#include <string>
#include <vector>

// Le os schemas (XSD) da NF-e e da NFC-e e monta o catalogo de campos, de onde saem o
// layout e o XML da nota (ver ClassXmlNFe). A tela dele e ferramenta de desenvolvimento, em Ferramentas >
// Experimentais.
//
// {
//     "versao": 1,
//     "origem": "PL_010.zip",                     // de onde veio, so para leitura
//     "campos": [                                 // na ordem do XML, com os grupos
//         { "caminho": "ide", "tipo": "grupo", "requerido": true },
//         { "caminho": "ide/natOp", "tipo": "texto", "minimo": 1, "tamanho": 60, "requerido": true, "descricao": "..." }
//     ],
//     "situacoes": [                              // o grupo que cada CST ou CSOSN abre
//         { "imposto": "ICMS", "campo": "CST", "valor": "00", "grupo": "det/imposto/ICMS/ICMS00" }
//     ]
// }
//
// Em cada campo:
// - caminho: a partir de infNFe. Atributo do XML tem "@" no nome (det/@nItem). O grupo
//   infNFeSupl, da NFC-e, fica fora de infNFe no XML, e tem "fora_infnfe". O mesmo caminho pode aparecer
//   mais de uma vez, quando o campo esta em mais de uma opcao do mesmo grupo;
// - tipo: grupo, texto, inteiro, decimal, data, data_hora, mes ou lista;
// - tamanho e minimo: de caracteres, no texto; tamanho, de digitos, no inteiro;
// - inteiros, casas e casas_minimas: digitos antes e depois do ponto, no decimal;
// - so_numeros: texto so com digitos, em que o zero a esquerda conta;
// - requerido: obrigatorio dentro do grupo e das condicoes em que ele esta;
// - maximo: quantas vezes pode repetir, se for mais de uma (0 = sem limite);
// - condicoes: de fora para dentro, as escolhas e os conjuntos em que o campo esta:
//     { "tipo": "escolha", "id": "CNPJ", "opcao": "CPF", "obrigatoria": true }
//         so vale um dos campos com o mesmo id, no mesmo grupo; a opcao e o primeiro campo dela,
//     { "tipo": "conjunto", "id": "vBCIS" }
//         o conjunto e opcional, mas os campos dele vao juntos; pode ter "maximo";
// - opcoes: valores aceitos na lista. O "texto" vem da descricao do schema, quando da para
//   separar: serve de ajuda. Os nomes de CST da tela sao os da familia tributaria;
// - padrao: expressoes que o valor precisa atender; tipo_xsd: o tipo no schema.
class ClassSchemaNFe
{
public:
    using Json = nlohmann::ordered_json;

    // Aceita o pacote de schemas (.zip, como vem do Portal da NF-e), o nfe_v4.00.xsd dele ja
    // extraido, com os outros ao lado, ou um catalogo ja gravado (.json). Lanca ERPException.
    static Json Abrir(const wxString& arquivo);

    struct Diferenca
    {
        wxString mudanca; // "Entrou", "Saiu" ou "Mudou"
        wxString caminho;
        wxString detalhe;
    };
    // O que mudou do catalogo anterior para o novo.
    static std::vector<Diferenca> Comparar(const Json& anterior, const Json& novo);

    // Completa um layout (.struct.json) com o que o catalogo diz de cada campo que tem "nfe", e devolve
    // o que mudou. Nada do que foi escolhido no layout se perde:
    // - tamanho_maximo e tamanho_minimo, em texto sem mascara e inteiro: so quando faltam ou deixam passar
    //   o que a nota recusa;
    // - opcoes: os codigos novos entram no fim. O que saiu do schema e so avisado, porque pode
    //   haver registro com ele;
    // - requerido_nfe: entra no campo que toda nota tem, a nao ser que o layout ja diga false.
    // Nao mexe em precisao, mascara, tipo e textos.
    static std::vector<Diferenca> CompletarLayout(Json& estrutura, const Json& catalogo);

    // Textos para mostrar um campo do catalogo.
    static wxString Tamanho(const Json& campo);
    static wxString Obrigatorio(const Json& campo);
    static wxString Condicoes(const Json& campo);
    static wxString Opcoes(const Json& campo);

private:
    using Arquivos = std::map<wxString, std::string>; // nome sem a pasta e conteudo

    Arquivos arquivos;
    std::map<wxString, std::unique_ptr<wxXmlDocument>> lidos;
    std::map<std::string, const wxXmlNode*> tipos;
    Json campos = Json::array();

    explicit ClassSchemaNFe(Arquivos arquivos);
    static Arquivos LerZip(const wxString& arquivo);
    static Arquivos LerPasta(const wxString& arquivo);

    Json Catalogo(const wxString& origem);
    static Json Situacoes(const Json& campos);
    void LerSchema(const wxString& nome);
    const wxXmlNode* Tipo(const wxXmlNode* no, std::string& nome) const;

    // "pasta" e o caminho do grupo, com a barra no fim.
    void Grupo(const wxXmlNode* tipo, const std::string& pasta, int nivel);
    void Conteudo(const wxXmlNode* no, const std::string& pasta, const Json& condicoes, int nivel);
    void Elemento(const wxXmlNode* no, const std::string& pasta, const Json& condicoes, int nivel);
    void Atributo(const wxXmlNode* no, const std::string& pasta);
    void Valor(const wxXmlNode* tipo, const std::string& nome_tipo, const std::string& descricao, Json& campo) const;
};
