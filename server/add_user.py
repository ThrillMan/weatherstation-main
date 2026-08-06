from app import app, db
from models import User
import sys

def add_user(username, password, role="user"):
    with app.app_context():
        if User.query.filter_by(username=username).first():
            print(f"User '{username}' already exists.")
            return
        user = User(username=username, role=role)
        user.set_password(password)
        db.session.add(user)
        db.session.commit()
        print(f"User '{username}' with role '{role}' added successfully!")

if __name__ == "__main__":
    if len(sys.argv) != 4:
        print("Usage: python3 add_user.py <username> <password> <role>")
    else:
        add_user(sys.argv[1], sys.argv[2], sys.argv[3])
