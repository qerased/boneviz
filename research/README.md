# Research iteration 01

Компактный синтетический эксперимент, Python 3.9+ standard library, без установки пакетов.
Не запускает приложение, не импортирует FBX и не измеряет accuracy.

Из корня workspace `/home/rroommaa/diplom`:

```bash
python3 -B boneviz/research/run_experiments.py
python3 -B -m unittest discover -s boneviz/research -p 'test_*.py' -v
```

Альтернатива из `/home/rroommaa/diplom/boneviz`:

```bash
python3 -B research/run_experiments.py
python3 -B -m unittest discover -s research -p 'test_*.py' -v
```

Скрипт разрешает пути относительно себя; его можно запускать из другого cwd.
Он перезаписывает только собственные `results/raw.json`, CSV, summary и manifest.
Тесты не пишут файлы. `-B` исключает создание pycache.

- [Модель и интерпретация](../../docs/iteration_01/02_mathematical_model.md).
- `model.py`: arc-length boundary, подавление degree-2 положительного дерева с provenance, полный перебор листовых соответствий малой звезды, плоские FK и аналитический 2R IK.
- `run_experiments.py`: seeded subdivision и similarity transforms; расстояния и hierarchy 5→4→3; ambiguity; контактный контрпример; 121 цель × 3 механизма.
- `config.json`: seed, размеры, допуски, длины и суставные ограничения.
- `test_model.py`: 11 исполняемых тестов, включая отрицательные случаи и независимую проверку FK-свидетельств.
- `results/raw.json`: все входы и выходы опытов; `subdivisions.csv`, `invariance.csv`, `ambiguity.csv`, `ik.csv`: таблицы; массивы в ячейках кодируются JSON. В JSON `null` residual/angles означает недостижимость; CSV scalar None — пустая ячейка.
- `results/manifest.json`: среда, SHA-256 исходников/config/raw; время не включено для детерминированности.
- `results/test_report.txt`, `results/reproducibility.json`: результаты контрольного запуска и повторного сравнения SHA.
- [Краткая интерпретация](results/interpretation.md).

Контракт: конечные положительные длины, простое связное дерево для suppression, фиксированные базы и плоские revolute joints для IK. Модель не предназначена для произвольных невалидных импортированных данных. Структурный pooling не удаляет исходную кинематику. Neural convolution, field pooling и автоматический retargeting не реализованы.
