#pragma once

#include "FrameCadastro.h"

// As telas de cada tabela que um campo lookup pode usar. Tabela nova entra aqui, e vale
// para todos os cadastros.
struct CadastroLookup
{
    wxString tabela;
    std::string menu; // chave da permissao em ClassMenu
    std::function<std::unique_ptr<FramePesquisa>(wxWindow*, std::shared_ptr<ClassDatabase>)> pesquisa;
    std::function<FrameCadastro*(wxWindow*, std::shared_ptr<ClassDatabase>)> cadastro;
};

// Lanca ERPException se a tabela nao estiver na lista.
const CadastroLookup& ProcurarCadastroLookup(const wxString& tabela);
