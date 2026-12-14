# Script do PlatformIO: grava models/srmodels.bin (modelo da palavra de ativação)
# na partição "model" junto com o firmware, a cada upload.
# O endereço é lido da tabela de partições configurada no platformio.ini.
import csv
import os

Import("env")  # noqa: F821 (fornecido pelo PlatformIO)

project = env.subst("$PROJECT_DIR")
model_bin = os.path.join(project, "models", "srmodels.bin")

part_name = env.GetProjectOption("board_build.partitions")
part_file = os.path.join(project, part_name)
if not os.path.isfile(part_file):
    part_file = os.path.join(env.PioPlatform().get_package_dir("framework-arduinoespressif32"),
                             "tools", "partitions", part_name)

offset = None
with open(part_file, newline="") as f:
    for row in csv.reader(f):
        if row and not row[0].strip().startswith("#") and row[0].strip() == "model":
            offset = row[3].strip()

if offset and os.path.isfile(model_bin):
    env.Append(FLASH_EXTRA_IMAGES=[(offset, model_bin)])  # imagem "factory" combinada
    # O comando de upload já foi montado antes deste script: acrescenta o modelo nele também
    if "uploadfs" not in COMMAND_LINE_TARGETS:  # noqa: F821
        env.Append(UPLOADERFLAGS=[offset, model_bin])
    print("srmodels.bin -> particao 'model' em %s" % offset)
else:
    print("AVISO: srmodels.bin ou particao 'model' nao encontrados; palavra de ativacao desativada")
