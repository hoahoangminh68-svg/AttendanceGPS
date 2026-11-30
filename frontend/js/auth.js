
// Chuyển trang nếu đã đăng nhập
(function checkExistingLogin() {
    const token = localStorage.getItem("authToken");
    const role = localStorage.getItem("userRole");

    if (token && role === "teacher") {
        window.location.href = "teacher/dashboard.html";
    } else if (token && role === "student") {
        window.location.href = "student/dashboard.html";
    }
})();

// Chuyển đổi giữa đăng nhập và đăng ký
const loginSection = document.getElementById("loginSection");
const registerSection = document.getElementById("registerSection");

document.getElementById("showRegister").addEventListener("click", function (event) {
    event.preventDefault();
    loginSection.style.display = "none";
    registerSection.style.display = "block";
});

document.getElementById("showLogin").addEventListener("click", function (event) {
    event.preventDefault();
    registerSection.style.display = "none";
    loginSection.style.display = "block";
});

// Xử lý đăng nhập
document.getElementById("loginForm").addEventListener("submit", async function (event) {
    event.preventDefault();

    const email = document.getElementById("email").value.trim();
    const password = document.getElementById("password").value;
    const message = document.getElementById("loginMessage");
    const button = document.getElementById("loginButton");

    message.textContent = "";
    button.disabled = true;
    button.textContent = "Đang đăng nhập...";

    try {
        const result = await loginAPI(email, password);

        localStorage.setItem("authToken", result.token);
        localStorage.setItem("userRole", result.user.role);
        localStorage.setItem("userId", result.user.id);

        if (result.user.role === "teacher") {
            window.location.href = "teacher/dashboard.html";
        } else {
            window.location.href = "student/dashboard.html";
        }
    } catch (error) {
        message.textContent = error.message;
        message.style.color = "red";
    } finally {
        button.disabled = false;
        button.textContent = "Đăng nhập";
    }
});

// Xử lý đăng ký sinh viên
document.getElementById("registerForm").addEventListener("submit", async function (event) {
    event.preventDefault();

    const fullName = document.getElementById("registerName").value.trim();
    const studentCode = document.getElementById("registerStudentCode").value.trim();
    const email = document.getElementById("registerEmail").value.trim();
    const password = document.getElementById("registerPassword").value;

    const message = document.getElementById("registerMessage");
    const button = document.getElementById("registerButton");

    message.textContent = "";
    button.disabled = true;
    button.textContent = "Đang đăng ký...";

    try {
        await apiRequest("/api/auth/register", {
            method: "POST",
            body: JSON.stringify({
                full_name: fullName,
                student_code: studentCode,
                email: email,
                password: password
            })
        });

        message.style.color = "green";
        message.textContent = "Đăng ký thành công! Hãy đăng nhập.";

        document.getElementById("registerForm").reset();

        setTimeout(function () {
            registerSection.style.display = "none";
            loginSection.style.display = "block";
            document.getElementById("email").value = email;
            message.textContent = "";
        }, 1500);

    } catch (error) {
        message.style.color = "red";
        message.textContent = error.message;
    } finally {
        button.disabled = false;
        button.textContent = "Đăng ký";
    }
});
