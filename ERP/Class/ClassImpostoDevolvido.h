#pragma once

#include "ClassCadastro.h"
#include "Decimal.h"
#include "LeitorNFe.h"
#include <set>
#include <string>
#include <vector>

// Os impostos de um item da nota de devolucao, copiados do XML da nota que trouxe a mercadoria, na parte que volta. Nada
// e calculado por regra, e por isso a soma das devolucoes de um item e igual a da nota.
//
// Os campos vem do layout "nota_fiscal": o atributo "nfe" diz de onde cada um sai no XML. Os percentuais e os codigos vem
// como estao, e os valores e as quantidades, na proporcao. Um campo novo no layout e copiado sem mudar nada aqui.
//
// Depois, o grupo do ICMS e acertado para a empresa que devolve (CST ou CSOSN), e o ICMS ST e o IPI vao para onde ela
// escolheu no cadastro.
class ClassImpostoDevolvido
{
public:
    using Json = ClassCadastro::Json;

    struct Empresa // a que devolve
    {
        bool simples = false;       // usa CSOSN
        bool ipi_devolvido = true;  // nao aproveita o IPI, e ele vai em impostoDevol, e nao no campo do IPI
        bool st_no_campo = false;   // e nao em outras despesas
        bool mesmo_estado = true;   // que o do fornecedor
    };
    struct Parte // do item, nesta devolucao
    {
        Decimal quantidade; // do item inteiro, na nota de origem
        Decimal antes;      // nas outras devolucoes
        Decimal agora;
        std::vector<Json> outras; // os itens das notas das outras. Vazio se alguma nao tem nota
        bool deduz_desoneracao = false; // o desconto daqui ja tem o ICMS desonerado
        bool cobrado = false;           // o IBS, a CBS e o Seletivo entram no total
        // Da devolucao, que manda no total da nota:
        Decimal v_ipi, v_st, v_fcp_st, v_ibs, v_cbs, v_is;
    };
    struct Resumo // para o CFOP e para as informacoes da nota
    {
        bool com_st = false; // a mercadoria esta na substituicao tributaria
        Decimal base_st, v_st, base_fcp_st, v_fcp_st; // o que foi para outras despesas
        Decimal v_ipi; // devolvido
    };

    // "nota" e o cadastro do layout "nota_fiscal".
    ClassImpostoDevolvido(ClassDatabase& database, const ClassCadastro& nota, const Empresa& empresa)
        : database(database), nota(nota), empresa(empresa) {}

    // Preenche os impostos do item, que ja tem "desconto" e "outras" da devolucao, e muda os dois se for preciso.
    // Lanca ERPException se algo da nota nao puder ser copiado.
    Resumo Copiar(const LeitorNFe::Grupo& det, const Parte& parte, Json& item) const;

private:
    ClassDatabase& database;
    const ClassCadastro& nota;
    const Empresa empresa;

    Decimal Proporcao(const std::string& grupo, const std::string& campo, const Decimal& inteiro, const Parte& parte, int casas) const;
    void CopiarGrupo(const LeitorNFe::Grupo& det, const Parte& parte, const std::string& grupo, Json& item) const;
    void AcertarICMS(const LeitorNFe::Grupo& det, const Parte& parte, Json& item, Resumo& resumo) const;
    void AcertarIPI(const Parte& parte, Json& item, Resumo& resumo) const;
    void AcertarPisCofins(Json& item) const;
    void AcertarReforma(const Parte& parte, Json& item) const;
};
