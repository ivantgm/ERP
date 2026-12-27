#pragma once

#include <wx/string.h>
#include <vector>

// Comandos que preenchem a tabela ncm, em SQLite e MySQL. A descricao de cada codigo junta
// as dos niveis acima dele, como em "De algodao < Camisetas, de malha".
std::vector<wxString> SqlInserirNCM(void);
