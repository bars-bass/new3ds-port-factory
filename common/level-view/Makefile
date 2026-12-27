# Показ статичного мира уровня. Это не игра: врагов, героев и логики нет.
NAME := level-view
TITLE := Просмотр уровня
DESC := Мир уровня из файлов игры
EXTRA := build/level.o
include ../../tools/port.mk
build/level.o: ../platform-test/source/level.cpp | build
	$(X)g++.exe $(FLAGS) $(CXXSTD) -MMD -c $< -o $@
