#pragma once

#include "ClassDatabase.h"
#include <wx/datetime.h>
#include <map>
#include <utility>
#include <vector>

// Os numeros da NF-e e da NFC-e que ficaram sem uso: a procura, em Procurar(), e o que foi feito com cada um, na tabela
// nota_fiscal_inutilizacao, com uma linha por faixa.
//
// Desde 01/11/2026, AC, BA e SP dispensam o pedido de inutilizacao (Ajustes SINIEF 38 e 40/2026), e basta o controle interno.
// Nos outros estados, a Sefaz precisa ser avisada ate o dia 10 do mes seguinte, e o ERP ainda nao envia esse pedido.
//
// A procura e so na numeracao que o ERP conhece: em cada serie, do menor numero que ele usou ate o ultimo. O que foi emitido
// antes, em outro programa, nao aparece.
class ClassInutilizacao
{
public:
    // nota_fiscal_inutilizacao.situacao. A lista das faixas mostra as que vem antes de SEM_USO no alfabeto.
    static constexpr const char* CONTROLE_INTERNO = "C"; // sem uso, com o motivo, e sem nada na Sefaz
    static constexpr const char* USADO_FORA = "F";       // a Sefaz ja o tem em outra nota, ou outro programa usou
    static constexpr const char* SEM_USO = "P";          // a nota que o tinha pegou outro, e ele so existe aqui. Falta resolver
    // Do pedido a Sefaz, que ainda nao existe: E enviado sem resposta, H homologado e J recusado.
    static constexpr const char* RESOLVIDAS = "('C', 'E', 'F', 'H')"; // estes numeros nao servem mais para uma nota

    static constexpr size_t MINIMO = 15, MAXIMO = 255; // letras do motivo
    static constexpr long MAIOR_NUMERO = 999999999;

    explicit ClassInutilizacao(ClassDatabase& database) : database(database) {}

    enum class Causa
    {
        Excluida,   // a nota foi excluida, e o numero nao era o ultimo
        Pulado,     // nenhuma nota do ERP tem
        Abandonado, // SEM_USO
        Pendente    // a nota ainda existe, e pode ser emitida com ele
    };
    struct Faixa
    {
        wxString modelo, serie;
        long primeiro = 0, ultimo = 0;
        Causa causa = Causa::Pulado;
        wxString desde; // data, em ISO, da nota ou da vizinha; pode ser vazia
        wxString Texto(void) const; // "número 12 da NF-e, série 1"
    };
    static wxString Nome(Causa causa);
    static wxDateTime Prazo(const wxString& desde); // dia 10 do mes seguinte; invalida sem a data

    // As faixas sem uso, pela serie e pelo numero, no ambiente em que a empresa esta. "empresa" e a empresa.id_pessoa.
    std::vector<Faixa> Procurar(const wxString& empresa) const;

    // O estado da empresa dispensa o pedido? Lanca ERPException se ela estiver sem o municipio.
    static bool Dispensa(const wxString& uf);

    // Guarda o que foi feito com as faixas, todas ou nenhuma. "situacao" e CONTROLE_INTERNO, so onde o pedido e dispensado,
    // ou USADO_FORA. Lanca ERPException se algum numero estiver em uma nota ou ja tiver sido resolvido.
    void Registrar(const wxString& empresa, const std::vector<Faixa>& faixas, const wxString& situacao, const wxString& motivo);
    // Desfaz o registro, e os numeros voltam a aparecer na procura. So os dois acima podem.
    void Excluir(const std::vector<wxString>& ids);

    // ---- Para quem numera as notas (ver ClassEmissorNFe). Dentro da transacao de quem chama.

    struct Numeracao
    {
        wxString empresa, modelo, ambiente, serie;
    };
    // O ultimo numero da faixa resolvida que tem este; 0 se nenhuma tem.
    static long Resolvido(ClassDatabase& database, const Numeracao& numeracao, long numero);
    // A nota vai pegar outro numero, e este fica para resolver.
    static void Abandonar(ClassDatabase& database, const Numeracao& numeracao, long numero, const wxString& motivo);
    // A Sefaz ja tem este numero, e ele nao vai aparecer como sem uso.
    static void JaUsado(ClassDatabase& database, const Numeracao& numeracao, long numero, int cstat, const wxString& motivo);

private:
    ClassDatabase& database;

    struct Trecho
    {
        long primeiro, ultimo;
    };
    struct Serie // o que se sabe de cada uma
    {
        std::vector<Trecho> usados;     // em notas e nas faixas resolvidas, em ordem e sem cruzar
        std::vector<Trecho> resolvidos; // so as faixas
        std::vector<Faixa> soltos;      // o resto, menos os que foram pulados
        std::vector<std::pair<long, wxString>> datas; // das notas, pelo numero
        long menor = 0, maior = 0;      // 0 = nenhum
        void Conhecer(long primeiro, long ultimo);
    };
    using Series = std::map<std::pair<long, long>, Serie>; // modelo e serie
    Series Ler(const wxString& empresa) const;
    wxString Ambiente(const wxString& empresa) const;
    void Conferir(const Series& series, const Faixa& faixa) const;
    static void Juntar(std::vector<Trecho>& trechos); // em ordem, unindo os que se tocam
    static std::vector<Trecho> Livres(const Trecho& trecho, const std::vector<Trecho>& ocupados);
    static void Inserir(ClassDatabase& database, const Numeracao& numeracao, const wxString& uf, long primeiro, long ultimo, const wxString& situacao,
        const wxString& justificativa, int cstat, const wxString& motivo);
};
