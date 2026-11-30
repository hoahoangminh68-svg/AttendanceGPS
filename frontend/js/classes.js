
// Kiểm tra quyền giáo viên
function checkTeacherAccess() {
    const token = localStorage.getItem("authToken");
    const role = localStorage.getItem("userRole");

    if (!token || role !== "teacher") {
        window.location.href = "../index.html";
        return false;
    }

    return true;
}

// Đăng xuất
async function handleLogout() {
    try {
        await logoutAPI();
    } catch (error) {
        console.error(error.message);
    } finally {
        localStorage.clear();
        window.location.href = "../index.html";
    }
}

// Hiển thị danh sách lớp học

async function loadClasses() {
    const tableBody = document.getElementById("classTableBody");
    const message = document.getElementById("classListMessage");

    try {
        const result = await apiRequest("/api/classes");
        const classes = Array.isArray(result.classes)
            ? result.classes
            : Object.values(result.classes || {});

        tableBody.innerHTML = "";

        const enrollSelect = document.getElementById("enrollClass");
        const viewSelect = document.getElementById("viewClass");

        enrollSelect.innerHTML = '<option value="">-- Chọn lớp học --</option>';
        viewSelect.innerHTML = '<option value="">-- Chọn lớp học --</option>';

        if (classes.length === 0) {
            tableBody.innerHTML = '<tr><td colspan="4">Chưa có lớp học nào.</td></tr>';
            return;
        }

        classes.forEach((item, index) => {
            const row = document.createElement("tr");

            [index + 1, item.class_name, item.subject_name, item.id]
                .forEach(value => {
                    const cell = document.createElement("td");
                    cell.textContent = value ?? "";
                    row.appendChild(cell);
                });

            tableBody.appendChild(row);

            const option1 = document.createElement("option");
            option1.value = item.id;
            option1.textContent = `${item.class_name} - ${item.subject_name}`;
            enrollSelect.appendChild(option1);

            const option2 = option1.cloneNode(true);
            viewSelect.appendChild(option2);
        });

    } catch (error) {
        message.textContent = "Không thể tải danh sách: " + error.message;
        tableBody.innerHTML = "";
    }
}


// Tạo lớp học
async function createClass(event) {
    event.preventDefault();

    const className = document.getElementById("className").value.trim();
    const subjectName = document.getElementById("subjectName").value.trim();
    const message = document.getElementById("classMessage");
    const button = document.getElementById("createClassButton");

    if (!className || !subjectName) {
        message.textContent = "Vui lòng nhập đầy đủ thông tin.";
        return;
    }

    button.disabled = true;
    button.textContent = "Đang tạo...";
    message.textContent = "";

    try {
        await apiRequest("/api/classes", {
            method: "POST",
            body: JSON.stringify({
                class_name: className,
                subject_name: subjectName
            })
        });

        message.style.color = "#16a34a";
        message.textContent = "Tạo lớp học thành công!";

        document.getElementById("createClassForm").reset();

        await loadClasses();

    } catch (error) {
        message.style.color = "#dc2626";
        message.textContent = error.message;

    } finally {
        button.disabled = false;
        button.textContent = "Tạo lớp học";
    }
}

async function enrollStudent(event) {
    event.preventDefault();

    const classId = document.getElementById("enrollClass").value;
    const studentCode = document.getElementById("studentCode").value.trim();
    const message = document.getElementById("enrollMessage");
    const button = document.getElementById("enrollButton");

    if (!classId || !studentCode) {
        message.textContent = "Vui lòng chọn lớp và nhập MSSV.";
        return;
    }

    button.disabled = true;
    message.textContent = "";

    try {
        await apiRequest("/api/enrollments", {
            method: "POST",
            body: JSON.stringify({
                class_id: Number(classId),
                student_code: studentCode
            })
        });

        message.style.color = "#16a34a";
        message.textContent = "Ghi danh sinh viên thành công!";

        document.getElementById("studentCode").value = "";

        // Neu dang xem cung lop thi cap nhat danh sach
        if (document.getElementById("viewClass").value === classId) {
            await loadClassStudents(classId);
        }

    } catch (error) {
        message.style.color = "#dc2626";
        message.textContent = error.message;
    } finally {
        button.disabled = false;
    }
}

async function loadClassStudents(classId) {
    const tableBody = document.getElementById("studentTableBody");
    const message = document.getElementById("studentListMessage");

    if (!classId) {
        tableBody.innerHTML =
            '<tr><td colspan="4">Chọn lớp để xem danh sách</td></tr>';
        return;
    }

    try {
        const result = await apiRequest(
            `/api/classes/students?class_id=${encodeURIComponent(classId)}`
        );

        const students = Array.isArray(result.students)
            ? result.students
            : [];

        tableBody.innerHTML = "";

        if (students.length === 0) {
            tableBody.innerHTML =
                '<tr><td colspan="4">Lớp chưa có sinh viên.</td></tr>';
            return;
        }

        students.forEach((student, index) => {
            const row = document.createElement("tr");

            [
                index + 1,
                student.student_code,
                student.full_name,
                student.email
            ].forEach(value => {
                const cell = document.createElement("td");
                cell.textContent = value ?? "";
                row.appendChild(cell);
            });

            tableBody.appendChild(row);
        });

        message.textContent = "";

    } catch (error) {
        message.textContent = "Không thể tải danh sách: " + error.message;
        tableBody.innerHTML = "";
    }
}


// Khoi tao trang
document.addEventListener("DOMContentLoaded", () => {
    if (!checkTeacherAccess()) return;

    document.getElementById("logoutButton")
        .addEventListener("click", handleLogout);

    document.getElementById("createClassForm")
        .addEventListener("submit", createClass);

    document.getElementById("enrollForm")
        .addEventListener("submit", enrollStudent);

    document.getElementById("viewClass")
        .addEventListener("change", function () {
            loadClassStudents(this.value);
        });

    loadClasses();
});
