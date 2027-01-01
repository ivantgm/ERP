#include "CadastrosLookup.h"
#include "FrameCadastroBanco.h"
#include "FrameCadastroCFOP.h"
#include "FrameCadastroCNAE.h"
#include "FrameCadastroCategoria.h"
#include "FrameCadastroClassTrib.h"
#include "FrameCadastroClassTribIS.h"
#include "FrameCadastroEmpresa.h"
#include "FrameCadastroFamiliaTributaria.h"
#include "FrameCadastroLocalEstoque.h"
#include "FrameCadastroCarteiraCobranca.h"
#include "FrameCadastroCentroCusto.h"
#include "FrameCadastroContaCorrente.h"
#include "FrameCadastroCondicaoPagamento.h"
#include "FrameCadastroFormaPagamento.h"
#include "FrameCadastroFornecedor.h"
#include "FrameCadastroPlanoContas.h"
#include "FrameCadastroMunicipio.h"
#include "FrameCadastroNCM.h"
#include "FrameCadastroNaturezaOperacao.h"
#include "FrameCadastroPessoa.h"
#include "FrameCadastroProduto.h"
#include "FrameCadastroProdutoFamilia.h"
#include "FrameCadastroProdutoLote.h"
#include "FrameCadastroMarca.h"
#include "FrameCadastroTransportadora.h"
#include "FrameCadastroUnidade.h"
#include "FramePesquisaBanco.h"
#include "FramePesquisaCFOP.h"
#include "FramePesquisaCNAE.h"
#include "FramePesquisaCategoria.h"
#include "FramePesquisaClassTrib.h"
#include "FramePesquisaClassTribIS.h"
#include "FramePesquisaEmpresa.h"
#include "FramePesquisaFamiliaTributaria.h"
#include "FramePesquisaLocalEstoque.h"
#include "FramePesquisaCarteiraCobranca.h"
#include "FramePesquisaCentroCusto.h"
#include "FramePesquisaContaCorrente.h"
#include "FramePesquisaCondicaoPagamento.h"
#include "FramePesquisaFormaPagamento.h"
#include "FramePesquisaFornecedor.h"
#include "FramePesquisaPlanoContas.h"
#include "FramePesquisaMunicipio.h"
#include "FramePesquisaNCM.h"
#include "FramePesquisaNaturezaOperacao.h"
#include "FramePesquisaPessoa.h"
#include "FramePesquisaProduto.h"
#include "FramePesquisaProdutoFamilia.h"
#include "FramePesquisaProdutoLote.h"
#include "FramePesquisaMarca.h"
#include "FramePesquisaTransportadora.h"
#include "FramePesquisaUnidade.h"

template <class TPesquisa, class TCadastro>
static CadastroLookup Telas(const wxString& tabela, const std::string& menu)
{
    using Banco = std::shared_ptr<ClassDatabase>;
    return { tabela, menu,
        [](wxWindow* janela, Banco database) { return std::make_unique<TPesquisa>(janela, database); },
        [](wxWindow* janela, Banco database) { return new TCadastro(janela, database); } };
}

const CadastroLookup& ProcurarCadastroLookup(const wxString& tabela)
{
    static const std::vector<CadastroLookup> lista = {
        Telas<FramePesquisaMunicipio, FrameCadastroMunicipio>("municipio", "municipios"),
        Telas<FramePesquisaCNAE, FrameCadastroCNAE>("cnae", "cnae"),
        Telas<FramePesquisaPessoa, FrameCadastroPessoa>("pessoa", "pessoas"),
        Telas<FramePesquisaCategoria, FrameCadastroCategoria>("categoria", "categorias"),
        Telas<FramePesquisaNCM, FrameCadastroNCM>("ncm", "ncm"),
        Telas<FramePesquisaCFOP, FrameCadastroCFOP>("cfop", "cfop"),
        Telas<FramePesquisaNaturezaOperacao, FrameCadastroNaturezaOperacao>("natureza_operacao", "naturezas_operacao"),
        Telas<FramePesquisaClassTrib, FrameCadastroClassTrib>("cclasstrib", "classificacao_ibs_cbs"),
        Telas<FramePesquisaClassTribIS, FrameCadastroClassTribIS>("cclasstrib_is", "classificacao_is"),
        Telas<FramePesquisaMarca, FrameCadastroMarca>("marca", "marcas"),
        Telas<FramePesquisaUnidade, FrameCadastroUnidade>("unidade", "unidades"),
        Telas<FramePesquisaProduto, FrameCadastroProduto>("produto", "produtos"),
        Telas<FramePesquisaProdutoFamilia, FrameCadastroProdutoFamilia>("produto_familia", "familias_produtos"),
        Telas<FramePesquisaEmpresa, FrameCadastroEmpresa>("empresa", "empresas"),
        Telas<FramePesquisaLocalEstoque, FrameCadastroLocalEstoque>("local_estoque", "locais_estoque"),
        Telas<FramePesquisaProdutoLote, FrameCadastroProdutoLote>("produto_lote", "lotes"),
        Telas<FramePesquisaFamiliaTributaria, FrameCadastroFamiliaTributaria>("familia_tributaria", "familias_tributarias"),
        Telas<FramePesquisaFornecedor, FrameCadastroFornecedor>("fornecedor", "fornecedores"),
        Telas<FramePesquisaTransportadora, FrameCadastroTransportadora>("transportadora", "transportadoras"),
        Telas<FramePesquisaBanco, FrameCadastroBanco>("banco", "bancos"),
        Telas<FramePesquisaCarteiraCobranca, FrameCadastroCarteiraCobranca>("carteira_cobranca", "carteiras_cobranca"),
        Telas<FramePesquisaCentroCusto, FrameCadastroCentroCusto>("centro_custo", "centros_custo"),
        Telas<FramePesquisaContaCorrente, FrameCadastroContaCorrente>("conta_corrente", "contas_correntes"),
        Telas<FramePesquisaCondicaoPagamento, FrameCadastroCondicaoPagamento>("condicao_pagamento", "condicoes_pagamento"),
        Telas<FramePesquisaFormaPagamento, FrameCadastroFormaPagamento>("forma_pagamento", "formas_pagamento"),
        Telas<FramePesquisaPlanoContas, FrameCadastroPlanoContas>("plano_contas", "plano_contas"),
    };
    for (const CadastroLookup& item : lista) {
        if (item.tabela == tabela) {
            return item;
        }
    }
    throw ERPException(wxString::Format(L"A tabela \"%s\" ainda não tem as telas para um campo lookup.", tabela));
}
