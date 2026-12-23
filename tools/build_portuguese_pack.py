"""Write languages/pt.txt, the Portuguese (Brazil) language pack (see tools/pack_builder.py).

Usage: python tools/build_portuguese_pack.py
"""
from pack_builder import write_pack
from pt_ui1 import UI1
from pt_ui2 import UI2
from pt_ui3 import UI3, COUNTED, TITLES

LEVELS = {
    "Entrance": "Entrada", "Outer Complex": "Complexo externo", "Recreation Rooms": "Salas de recreação", "Medical Lab": "Laboratório médico",
    "Garage": "Garagem", "Atmosphere Processor": "Processador atmosférico", "Atmosphere Basement": "Subsolo atmosférico",
    "Atmosphere Sub-level": "Subnível atmosférico", "Queen's Lair": "Covil da Rainha", "Queen's Lair 1": "Covil da Rainha 1",
    "Queen's Lair 2": "Covil da Rainha 2", "Queen's Lair 3": "Covil da Rainha 3", "Ammunition Dump": "Depósito de munição",
    "Ammunition Dump 2": "Depósito de munição 2", "Ammunition Dump 3": "Depósito de munição 3", "Security Catwalks": "Passarelas de segurança",
    "Living Quarters": "Alojamentos", "Canteen": "Cantina", "Meeting Tower": "Torre de reuniões", "Leadworks": "Fundição de chumbo",
    "Mining and Smelting": "Mineração e fundição", "Furnace Controls": "Controle dos fornos", "Lead Mould": "Molde de chumbo",
    "Tunnels and Ducts": "Túneis e dutos", "Tunnels and Ducts 1": "Túneis e dutos 1", "Tunnels and Ducts 2": "Túneis e dutos 2",
    "Tunnels": "Túneis", "Canyons and Catacombs": "Cânions e catacumbas", "Secrets": "Segredos", "Drop Lifts": "Elevadores de carga",
    "Egg Chambers": "Câmaras de ovos", "Inorganics 1": "Inorgânicos 1", "Inorganics 2": "Inorgânicos 2", "Pilot's Chamber": "Cabine do piloto",
}
ARENAS = {"Colony Hive": "Colmeia da colônia", "Foundry Lair": "Covil da fundição", "Derelict Lair": "Covil da carcaça"}
DIFFICULTIES = {"Acid Reign": "Reino do ácido", "Raging Terror": "Terror furioso", "Xenomania": "Xenomania"}

UI = {**UI1, **UI2, **UI3}

DUMP = """&0Aqui você pode reabastecer o arsenal,
&0mas só conseguimos ficar no ar por
&160 segundos&0: a zona está prestes a
&0se autodestruir.
#
&0Arme-se antes que a gente tire você."""
TUNNELS = """&0Paramos os ventiladores por um
&0instante. Entre e se arme com o
&0estoque que os detentos esconderam.
#
&0Calculamos que você tem &160 segundos&0."""
INORGANICS = """&0Detectamos mais materiais
&0inorgânicos na nave de osso.
&0Achamos que também é munição.
#
&0Você tem &145 segundos&0 para entrar e
&0se abastecer antes que a gente tire
&0você desta zona perigosa."""
BRIEFINGS = {
    "1.1.1": ("Entrada", """&0Limpe a entrada para a equipe de
&0desembarque dos fuzileiros: remova
&0as barricadas de caixas e barris e
&0acabe com os &1xenomorfos&0 que
&0encontrar.
#
&0Os &1barris&0 são blindados para o
&0transporte: sua 9 mm não faz nada
&0neles. Ache outro jeito."""),
    "1.1.2": ("Complexo externo", """&0Encontre a sala de distribuição
&0principal e ative os três painéis
&0de controle. Assim você poderá ir
&0mais fundo na colônia.
#
&0Recolha as &1cargas sísmicas&0: elas são
&0necessárias para derrubar as
&1paredes provisórias&0."""),
    "1.1.3": ("Depósito de munição 1", DUMP), "1.1.4": ("Depósito de munição 2", DUMP), "1.1.5": ("Depósito de munição 3", DUMP),
    "1.2.2": ("Salas de recreação", """&0A reconquista da colônia vai bem.
&0Mas, como temíamos, nosso pessoal
&0de &1segurança&0 está infectado e
&0precisa ser eliminado.
#
&0Acenda &1todas as luzes&0, destrua tudo
&0o que estiver vivo e recue para que
&0possamos retirar os corpos e ocupar
&0a área de novo."""),
    "1.3.1": ("Laboratório médico", """&0Outra área da colônia está
&0totalmente infectada.
#
&0Elimine todas as &1formas de vida
&1hostis&0 para que os fuzileiros
&0garantam a área e recolham as
&0amostras suspeitas.
#
&0Pegue todas as &1placas&0 para confirmar
&0que ninguém levou amostras sem
&0que nós soubéssemos."""),
    "1.4.1": ("Garagem", """&0Antes da infecção, alguns colonos
&0quiseram tirar amostras para
&0lucrar, supostamente a mando da
&0Companhia.
#
&0Todas as caixas passavam pela
&0garagem. &1Destrua todas as caixas e
&1o conteúdo&0 para acabar com esse
&0contrabando."""),
    "1.5.4": ("Subnível atmosférico", """&0Esta seção é o depósito ideal de
&0casulos xenomorfos e a beira do que
&0achamos ser o ninho da Rainha.
#
&0Lançamos &1sintéticos&0 para proteger os
&0colonos, mas todos os colonos
&0estão &1infectados&0. Os &1sintéticos&0
&0seguem de guarda. Elimine-os para
&0chegar ao covil."""),
    "1.5.5": ("Passarelas de segurança", """&0Aqui você pode reabastecer o
&0arsenal. O calor do processador é
&0enorme e pode derrubar os motores.
&0Só aguentamos &130 segundos&0."""),
    "1.6.1": ("Subsolo atmosférico", """&0Procure os colonos que restam e
&0recupere as &1placas&0 deles para medir
&0a rapidez e o alcance da infecção.
#
&0Achamos que esses &1colonos&0 ainda
&0estão vivos. Vasculhe bem a área
&0atrás de ninhos onde os mantenham."""),
    "1.6.2": ("Covil da Rainha", """&0Parece que você encontrou a
&1Rainha&0. Elimine-a para que apaguemos
&0qualquer vestígio de vida e voltemos
&0a povoar a colônia.
#
&0Boa sorte."""),
    "2.1.1": ("Alojamentos", """&0A prisão caiu diante de uma &1nova&0
&0cepa de xenomorfos.
#
&0Destrua tudo o que estiver vivo e
&1procure os depósitos de armas&0 dos
&0antigos detentos. Que nada te pare."""),
    "2.1.2": ("Cantina", """&0Esta é uma área de segurança máxima.
#
&0Todos os presos desapareceram.
&0As &1placas&0 deles estão espalhadas
&0pela seção inteira.
#
&1Recupere&0 todas as &1placas&0 para avaliar
&0a fundo as capacidades desta
&0nova cepa."""),
    "2.1.3": ("Torre de reuniões", """&0Precisamos de acesso à &1Torre de
&1reuniões central&0. Pela idade do
&0maquinário, muitos painéis das
&0plataformas ficam longe dos seus
&0mecanismos.
#
&1Baixe todos os elevadores&0 e &1abra
&1todas as portas&0 para dar acesso
&0livre à torre inteira."""),
    "2.2.2": ("Fundição de chumbo", """&0Sem manutenção, muitos &1canos de
&1gás pressurizado&0 da fundição se
&0deterioraram e entrar é muito
&0perigoso.
#
&0Encontre os painéis que alimentam
&0os &1jatos de chamas&0 e &1corte o
&1gás&0."""),
    "2.4.2": ("Túneis e dutos", TUNNELS), "2.4.3": ("Túneis e dutos", TUNNELS),
    "2.3.1": ("Mineração e fundição", """&0De novo tudo indica um plano ilegal
&0para levar amostras à Terra por
&0dinheiro. Algo totalmente &1contrário&0
&0à religião da prisão.
#
&1Destrua todas as caixas&0 que possam
&0conter amostras e qualquer ser
&0que cruzar seu caminho."""),
    "2.3.2": ("Controle dos fornos", """&0O calor e a pressão estouraram
&0canos de vapor: a área é muito
&0perigosa.
#
&0Entre, encontre os painéis do
&1vapor&0 e &1feche-o&0 para que outra
&0equipe possa entrar com segurança."""),
    "2.6.2": ("Molde de chumbo", """&0Vamos deixar você numa área habitada
&0por uma &1cepa canina&0 de xenomorfos.
&0É muito perigosa e frustrou todas
&0as tentativas de garantir a área.
#
&0Entre e &1abra todas as áreas&0
&0abrindo &1todas as portas pelos
&1painéis&0 da sala principal.
#"""),
    "2.6.3": ("Covil da Rainha", """&0Localizamos a Rainha. Precisamos
&0acabar com ela se quisermos refazer
&0a prisão para outros detentos.
#
&1Destrua-a&0 e &1toda a prole&0 dela
&0para que limpemos qualquer
&0rastro dessa coisa."""),
    "3.1.1": ("Túneis", """&0Achamos que a infecção saiu desta
&1nave de osso&0 abandonada. Precisamos
&0explorá-la para achar a origem dos
&0xenomorfos neste planeta.
#
&0Use os &1elevadores&0 biomecânicos e
&0abra caminho até a cabine do
&0piloto."""),
    "3.2.1": ("Cabine do piloto", """&0Destas câmaras se chega a toda a
&0nave de osso. Encontre a &1eclusa
&1ativa&0 para avançar.
#
&0A partir deste ponto central,
&0garanta cada seção para que nossas
&0equipes possam entrar."""),
    "3.3.1": ("Cânions e catacumbas", """&0Numa tentativa anterior de controlar
&0esta área, escaparam cepas &1caninas&0
&0de xenomorfos.
#
&0Procure os covis escondidos onde
&0elas se abrigam e &1destrua esses
&1xenomorfos&0."""),
    "3.2.2": ("Cabine do piloto", """&0Muito bem. Você voltou ao centro da
&0nave e abriu &1outra eclusa&0.
#
&0Não perca tempo. Ainda há áreas
&0para garantir e o tempo aperta."""),
    "3.5.1": ("Segredos", """&0A última equipe de desembarque foi
&0capturada e infectada. Encontre-os
&0e mate-os para que não gerem mais
&0dos seus.
#
&0Recolha as &1placas&0 deles como prova
&0de que cada um foi &1eliminado&0."""),
    "3.5.2": ("Inorgânicos 1", """&0Detectamos materiais inorgânicos
&0ao lado de uma área de xenomorfos
&0adultos. Achamos que é munição.
#
&0Você tem &145 segundos&0 para entrar e
&0se abastecer antes que a gente tire você."""),
    "3.2.3": ("Cabine do piloto", """&0Você volta à &1câmara principal&0 da
&0nave. Seu esforço abriu outra
&0seção que podemos garantir.
#
&0Infelizmente, você deixou entrar
&0alguns &1xenomorfos&0. Melhor
&1acabar com eles&0 antes de seguir."""),
    "3.7.1": ("Elevadores de carga", """&0Colocaram &1sintéticos&0 aqui para
&1desencorajar&0 os &1contrabandistas&0 de
&0amostras. Não podemos mais retirá-los
&0e eles matam assim que veem você.
#
&0Segundo nossos dados, a Companhia
&0pode perder esses... funcionários.
&1Elimine-os&0 para abrir a área."""),
    "3.5.3": ("Inorgânicos 2", INORGANICS),
    "3.2.4": ("Cabine do piloto", """&0Você volta à câmara principal da
&0nave. Outra seção se abriu. Pelo
&0número de guerreiros, você deve
&0estar bem dentro da nave de osso."""),
    "3.8.1": ("Câmaras de ovos", """&0Achamos que você está &1perto&0 do
&1berçário central&0, com ovos para
&0infectar qualquer colônia.
#
&1Destrua&0 todos os &1ovos&0 pelo futuro
&0de quem visitar este lugar
&0desolado."""),
    "3.2.5": ("Cabine do piloto", """&0Você se aproxima das últimas seções
&0da &1nave de osso&0. Cuidado: segundo
&0nossos dados, uma &1Rainha&0 está
&0construindo um ninho.
#
&1Limpe a câmara principal&0 de qualquer
&0ameaça para recolhermos o piloto
&0morto."""),
    "3.9.1": ("Covil da Rainha", """&0Chegou a última tarefa.
#
&0Tudo termina onde começou.
#
&0&1Você&0 precisa conseguir.
#"""),
}

if __name__ == "__main__":
    write_pack("pt", "Português (Brasil)", UI, LEVELS, ARENAS, DIFFICULTIES, COUNTED, TITLES, BRIEFINGS,
               "Conclua a seção {section}, fase {level}: {name}",
               "Conclua a seção {section}, fase {level} ({name}) com 100%: abates, segredos e objetivos",
               "Conclua a seção {section}, fase {level} ({name}) na dificuldade «{difficulty}»",
               "Encontre e conclua a seção {section}, suprimentos {level}: {name}", "Portuguese")
