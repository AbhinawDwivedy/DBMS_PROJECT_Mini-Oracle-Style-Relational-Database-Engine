CREATE TABLE students (id INT, name VARCHAR(50), grade INT, email VARCHAR(50));
INSERT INTO students VALUES (1, 'Alice', 90, 'alice@school.edu');
INSERT INTO students VALUES (2, 'Bob', 85, 'bob@gmail.com');
INSERT INTO students VALUES (3, 'Charlie', 70, NULL);
INSERT INTO students VALUES (4, 'Dave', 60, 'dave@hotmail.com');
INSERT INTO students VALUES (5, 'Eve', 95, 'eve@school.edu');

-- Test SELECT
SELECT * FROM students;

-- Test UPDATE
UPDATE students SET grade = 92 WHERE id = 1;
SELECT * FROM students WHERE id = 1;

-- Test DELETE
DELETE FROM students WHERE id = 4;
SELECT * FROM students;

-- Test LIKE
SELECT * FROM students WHERE name LIKE 'Ali%';
SELECT * FROM students WHERE email LIKE '%school.edu';

-- Test BETWEEN
SELECT * FROM students WHERE grade BETWEEN 80 AND 100;

-- Test IN
SELECT * FROM students WHERE name IN ('Bob', 'Eve', 'Zack');

-- Test IS NULL / IS NOT NULL
SELECT * FROM students WHERE email IS NULL;
SELECT * FROM students WHERE email IS NOT NULL;

-- Test Catalog Persistence (Create Index)
CREATE INDEX idx_grade ON students (grade);

EXIT
